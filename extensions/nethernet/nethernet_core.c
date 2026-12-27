/*
 * Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file nethernet_core.c
 * @brief What a Runtime object and everything it created share: the Fibers that wait, the rounds that wake them, the
 *        calls into the script and the shutdown.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "Zend/zend_exceptions.h"
#include "Zend/zend_fibers.h"
#include "Zend/zend_hrtime.h"
#include "Zend/zend_interfaces.h"

/* Longest wait for the closes of a runtime that is destroyed with listeners or sessions open, and one round. */
#define NETHERNET_SHUTDOWN_MS       2000U
#define NETHERNET_SHUTDOWN_ROUND_MS 10U

uint64_t php_nethernet_now_ms(void)
{
    return (uint64_t)(zend_hrtime() / 1000000U);
}

void php_nethernet_core_release(php_nethernet_core *core)
{
    if (--core->references == 0) {
        efree(core);
    }
}

/* Queues a Fiber for the end of the round. The queue takes the reference. */
static void php_nethernet_core_queue(php_nethernet_core *core, zend_object *fiber)
{
    if (core->ready_head + core->ready_count == core->ready_capacity) {
        if (core->ready_head != 0) {
            memmove(core->ready, core->ready + core->ready_head, core->ready_count * sizeof(zend_object *));
            core->ready_head = 0;
        } else {
            core->ready_capacity = core->ready_capacity != 0 ? core->ready_capacity * 2 : 16;
            core->ready = safe_erealloc(core->ready, core->ready_capacity, sizeof(zend_object *), 0);
        }
    }

    core->ready[core->ready_head + core->ready_count++] = fiber;
}

/* Queues the Fiber of a waiter for the end of the round. */
void php_nethernet_wake(php_nethernet_core *core, php_nethernet_waiter *waiter)
{
    if (waiter->fiber != NULL) {
        php_nethernet_core_queue(core, waiter->fiber);
        waiter->fiber = NULL;
    }
}

void php_nethernet_waiter_drop(php_nethernet_waiter *waiter)
{
    zend_object *const fiber = waiter->fiber;

    /* Letting go of the Fiber may destroy it, which runs code of the script. */
    if (fiber != NULL) {
        waiter->fiber = NULL;
        OBJ_RELEASE(fiber);
    }
}

/* Drops the Fiber of a waiter if it is the one given. */
static void php_nethernet_waiter_forget(php_nethernet_waiter *waiter, const zend_object *fiber)
{
    if (waiter->fiber == fiber) {
        php_nethernet_waiter_drop(waiter);
    }
}

/* Takes the running Fiber out of everything that would resume it. It searches the lists of the core, because the
 * object the Fiber waited on may be gone. */
static void php_nethernet_core_forget(php_nethernet_core *core, zend_object *fiber)
{
    for (size_t index = core->ready_head; index < core->ready_head + core->ready_count; index++) {
        if (core->ready[index] == fiber) {
            core->ready_count--;
            memmove(core->ready + index, core->ready + index + 1,
                    (core->ready_head + core->ready_count - index) * sizeof(zend_object *));
            OBJ_RELEASE(fiber);

            return;
        }
    }

    for (size_t index = 0; index < core->timer_count; index++) {
        if (core->timers[index].fiber == fiber) {
            core->timer_count--;
            memmove(core->timers + index, core->timers + index + 1,
                    (core->timer_count - index) * sizeof(php_nethernet_timer));
            OBJ_RELEASE(fiber);

            return;
        }
    }

    for (php_nethernet_link *link = core->links; link != NULL; link = link->next) {
        php_nethernet_waiter_forget(&link->reader, fiber);
        php_nethernet_waiter_forget(&link->writer, fiber);
        php_nethernet_waiter_forget(&link->opener, fiber);
    }
}

bool php_nethernet_may_wait(void)
{
    if (zend_fiber_switch_blocked()) {
        zend_throw_error(NULL, "This method waits and cannot be called from a callback of the runtime");

        return false;
    }

    if (EG(active_fiber) == NULL) {
        zend_throw_error(
            NULL, "This method waits: call it inside a Fiber started with BetterAltay\\Nethernet\\Runtime::spawn()");

        return false;
    }

    return true;
}

/* Suspends the running Fiber, which a waiter or a timer holds, until the runtime resumes it. Returns false with an
 * exception pending. */
bool php_nethernet_core_suspend(php_nethernet_core *core)
{
    zend_object *const fiber = &EG(active_fiber)->std;

    /* A Fiber that is destroyed instead of resumed comes back here after the objects it waited on were freed,
     * so the core is held across the wait. */
    core->waiting++;
    core->references++;
    zend_call_known_function(php_nethernet_fiber_suspend, NULL, zend_ce_fiber, NULL, 0, NULL, NULL);
    core->waiting--;

    if (core->resumed != fiber) {
        php_nethernet_core_forget(core, fiber);

        if (EG(exception) == NULL) {
            zend_throw_error(NULL, "A Fiber that waits on the runtime may only be resumed by the runtime");
        }
    }

    core->resumed = NULL;
    php_nethernet_core_release(core);

    return EG(exception) == NULL;
}

/* Suspends the calling Fiber until php_nethernet_wake() on the waiter. Returns false with an exception pending. */
bool php_nethernet_await(php_nethernet_core *core, php_nethernet_waiter *waiter)
{
    if (!php_nethernet_may_wait()) {
        return false;
    }

    if (waiter->fiber != NULL) {
        zend_throw_error(NULL, "Another Fiber is already waiting for this");

        return false;
    }

    waiter->fiber = &EG(active_fiber)->std;
    GC_ADDREF(waiter->fiber);

    return php_nethernet_core_suspend(core);
}

/* Wakes the sleeping Fibers whose time came. */
static void php_nethernet_core_fire_timers(php_nethernet_core *core)
{
    const uint64_t now = php_nethernet_now_ms();
    size_t kept = 0;

    for (size_t index = 0; index < core->timer_count; index++) {
        if (core->timers[index].due_ms <= now) {
            php_nethernet_core_queue(core, core->timers[index].fiber);
        } else {
            core->timers[kept++] = core->timers[index];
        }
    }

    core->timer_count = kept;
}

/* Returns how long a round may wait: until the next timer, and never past the limit. */
static uint32_t php_nethernet_core_wait(const php_nethernet_core *core, const uint32_t limit_ms)
{
    const uint64_t now = php_nethernet_now_ms();
    uint64_t wait = limit_ms;

    if (core->ready_count != 0) {
        return 0;
    }

    for (size_t index = 0; index < core->timer_count; index++) {
        const uint64_t due = core->timers[index].due_ms;

        const uint64_t left = due <= now ? 0 : due - now;

        wait = left < wait ? left : wait;
    }

    return (uint32_t)wait;
}

/* Resumes the Fibers that became ready; an exception of one of them stops the round and reaches the caller. */
static void php_nethernet_core_resume_ready(php_nethernet_core *core)
{
    /* Fibers woken while these run are resumed in the next round, so a busy Fiber cannot starve the network. Those
     * an exception keeps from running stay queued, so none loses its wake-up. */
    for (size_t left = core->ready_count; left != 0 && core->ready_count != 0 && EG(exception) == NULL; left--) {
        zend_object *const fiber = core->ready[core->ready_head++];

        core->ready_count--;
        core->resumed = fiber;
        zend_call_known_instance_method_with_0_params(php_nethernet_fiber_resume, fiber, NULL);
        core->resumed = NULL;
        OBJ_RELEASE(fiber);
    }

    if (core->ready_count == 0) {
        core->ready_head = 0;
    }
}

/* The work of a round: network events, timers, the Fibers, then the logger. */
static void php_nethernet_core_turn(php_nethernet_core *core, const uint32_t timeout_ms)
{
    php_nethernet_watches_sweep(core);

    const nethernet_status status = nethernet_runtime_poll(core->runtime, php_nethernet_core_wait(core, timeout_ms));

    if (core->exiting || core->bailed) {
        return;
    }

    if (status != NETHERNET_STATUS_OK) {
        php_nethernet_throw(status);

        return;
    }

    php_nethernet_core_fire_timers(core);
    php_nethernet_core_resume_ready(core);

    /* The logger runs outside the callbacks of libnethernet, so it may send and close. */
    if (EG(exception) == NULL) {
        php_nethernet_log_deliver(core);
    }
}

/* Runs one round, then what its callbacks could not do from inside: exit() and fatal errors. Returns false with an
 * exception pending. */
bool php_nethernet_core_round(php_nethernet_core *core, const uint32_t timeout_ms)
{
    if (core->in_round) {
        zend_throw_error(NULL, "The runtime is already running: poll() and run() cannot be called from a callback or a "
                         "Fiber of the runtime");

        return false;
    }

    core->in_round = true;

    zend_try
    {
        php_nethernet_core_turn(core, timeout_ms);
    }
    zend_catch
    {
        core->bailed = true;
    }
    zend_end_try();

    core->in_round = false;

    if (core->bailed) {
        core->bailed = false;
        zend_bailout();
    }

    if (core->exiting) {
        core->exiting = false;
        zend_throw_unwind_exit();
    }

    return EG(exception) == NULL;
}

/* Takes the exception a callable left. A warning tells of it; exit() is kept for the end of the round. */
static void php_nethernet_core_catch(php_nethernet_core *core)
{
    if (!zend_is_unwind_exit(EG(exception))) {
        zend_exception_error(EG(exception), E_WARNING);
    }

    /* The warning runs the error handler of the script, which may call exit() as well. */
    core->exiting = EG(exception) != NULL && zend_is_unwind_exit(EG(exception));
    zend_clear_exception();
}

bool php_nethernet_call(php_nethernet_core *core, zval *callable, const uint32_t count, zval *arguments)
{
    zend_execute_data *const frame = EG(current_execute_data);
    volatile bool accepted = false;

    if (core->dying || core->exiting || core->bailed) {
        return false;
    }

    /* A Fiber suspended in here would take the frames of libnethernet with it. */
    zend_fiber_switch_block();

    zend_try
    {
        zval result;

        ZVAL_UNDEF(&result);
        call_user_function(NULL, NULL, callable, &result, count, arguments);

        const bool returned = EG(exception) == NULL && zend_is_true(&result);

        /* Freeing the result may run a destructor, which is code of the script as well. */
        zval_ptr_dtor(&result);

        if (EG(exception) != NULL) {
            php_nethernet_core_catch(core);
        } else {
            accepted = returned;
        }
    }
    zend_catch
    {
        core->bailed = true;
        EG(current_execute_data) = frame;
    }
    zend_end_try();

    zend_fiber_switch_unblock();

    return accepted;
}

/* Whether something that was told to close has not reported it. Operations and dials that did not open cannot be told:
 * the destruction of the runtime ends them, so nobody waits for them. */
static bool php_nethernet_core_has_open(const php_nethernet_core *core)
{
    for (const php_nethernet_link *link = core->links; link != NULL; link = link->next) {
        const bool dialing =
            link->kind == PHP_NETHERNET_LINK_SESSION && link->session == NULL && link->parent == NULL;

        if (!link->closed && !dialing && link->kind != PHP_NETHERNET_LINK_OPERATION) {
            return true;
        }
    }

    return false;
}

/* Destroys the runtime of a core. libnethernet reports the close of everything still open while it does; nothing
 * is resumed any more, and the links are freed afterwards, when no callback can reach them. */
static void php_nethernet_core_shutdown(php_nethernet_core *core)
{
    if (core->runtime == NULL) {
        return;
    }

    /* The callbacks of the shutdown may free links; a core reference keeps the list head valid meanwhile. */
    core->references++;
    core->dying = true;

    /* libnethernet frees a listener or a session when it has reported its close, so everything is closed and the
     * runtime is driven until the reports arrive, for a bounded time. */
    php_nethernet_watches_shutdown(core);

    /* A close may be reported at once. The hold keeps the link, which knows the next one; those that end here are
     * freed with the rest below. */
    for (php_nethernet_link *link = core->links; link != NULL; link = link->next) {
        link->holds++;
        php_nethernet_link_close(link);
        link->holds--;
    }

    const uint64_t deadline = php_nethernet_now_ms() + NETHERNET_SHUTDOWN_MS;

    while (php_nethernet_core_has_open(core) && php_nethernet_now_ms() < deadline &&
           nethernet_runtime_poll(core->runtime, NETHERNET_SHUTDOWN_ROUND_MS) == NETHERNET_STATUS_OK) {
        /* The poll in the condition is the work: it waits for and delivers the close reports. */
    }

    for (php_nethernet_link *link = core->links; link != NULL; link = link->next) {
        if (link->session != NULL) {
            nethernet_session_release(link->session);
            link->session = NULL;
        }
    }

    /* What had not finished may still report to its link while the runtime is destroyed. The callbacks only note it:
     * they find no runtime to call, and no code of the script runs because the core is dying. */
    nethernet_runtime *const runtime = core->runtime;

    core->runtime = NULL;
    nethernet_runtime_destroy(runtime);

    /* Nothing calls back any more. A link that never heard the end of its work ends here. */
    for (php_nethernet_link *link = core->links; link != NULL; link = link->next) {
        link->closed = true;
        link->listener = NULL;
        link->account = NULL;
        link->open = false;

        /* The Fibers that wait are let go of when the shutdown ends: destroying one runs code of the script. */
        php_nethernet_wake(core, &link->reader);
        php_nethernet_wake(core, &link->writer);
        php_nethernet_wake(core, &link->opener);
    }

    /* Objects that are still alive keep their link, now inert, until they are freed. Freeing a link lets go of
     * the objects it queued, which frees their links too, so the walk starts over after every one. */
    for (php_nethernet_link *link = core->links; link != NULL;) {
        if (link->pending != NULL) {
            zend_object *const pending = link->pending;

            link->pending = NULL;
            OBJ_RELEASE(pending);
            link = core->links;
        } else if (link->object == NULL && link->holds == 0) {
            php_nethernet_link_settle(link);
            link = core->links;
        } else {
            link = link->next;
        }
    }

    /* Destroying a Fiber unwinds it, which runs code of the script, so the queues are emptied first. */
    zend_object **const ready = core->ready;
    php_nethernet_timer *const timers = core->timers;
    const size_t ready_head = core->ready_head;
    const size_t ready_count = core->ready_count;
    const size_t timer_count = core->timer_count;

    core->ready = NULL;
    core->timers = NULL;
    core->ready_head = 0;
    core->ready_count = 0;
    core->ready_capacity = 0;
    core->timer_count = 0;
    core->timer_capacity = 0;

    for (size_t index = 0; index < ready_count; index++) {
        OBJ_RELEASE(ready[ready_head + index]);
    }

    for (size_t index = 0; index < timer_count; index++) {
        OBJ_RELEASE(timers[index].fiber);
    }

    if (ready != NULL) {
        efree(ready);
    }

    if (timers != NULL) {
        efree(timers);
    }

    /* Last, because freeing the callable may run code of the script. */
    php_nethernet_log *const log = core->log;

    core->log = NULL;
    php_nethernet_log_free(log);
    php_nethernet_core_release(core);
}

HashTable *php_nethernet_runtime_get_gc(zend_object *std, zval **table, int *count)
{
    const php_nethernet_core *const core = php_nethernet_object_from(std)->core;
    zend_get_gc_buffer *const buffer = zend_get_gc_buffer_create();

    /* Only the runtime resumes the Fibers it holds, so they are garbage when it is. */
    if (core != NULL) {
        for (size_t index = 0; index < core->ready_count; index++) {
            zend_get_gc_buffer_add_obj(buffer, core->ready[core->ready_head + index]);
        }

        for (size_t index = 0; index < core->timer_count; index++) {
            zend_get_gc_buffer_add_obj(buffer, core->timers[index].fiber);
        }

        /* What a Fiber is opening is known to that Fiber alone, where the collector cannot see it. */
        for (const php_nethernet_link *link = core->links; link != NULL; link = link->next) {
            php_nethernet_waiter_gc(buffer, &link->opener);
        }

        php_nethernet_log_gc(buffer, core->log);
    }

    zend_get_gc_buffer_use(buffer, table, count);

    return zend_std_get_properties(std);
}

void php_nethernet_runtime_free(zend_object *std)
{
    php_nethernet_object *const object = php_nethernet_object_from(std);

    if (object->core != NULL) {
        php_nethernet_core_shutdown(object->core);
        php_nethernet_core_release(object->core);
        object->core = NULL;
    }

    zend_object_std_dtor(std);
}

void php_nethernet_waiter_gc(zend_get_gc_buffer *buffer, const php_nethernet_waiter *waiter)
{
    if (waiter->fiber != NULL) {
        zend_get_gc_buffer_add_obj(buffer, waiter->fiber);
    }
}
