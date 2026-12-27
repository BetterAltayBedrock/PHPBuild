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
 * @file worker.c
 * @brief Worker: one event loop, one timer wheel and one mailbox, run by one thread.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/runtime/worker.h"

#include <stdalign.h>
#include <stdio.h>

#include "core/concurrency/atomic.h"
#include "core/concurrency/thread/thread.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"

#define WORKER_THREAD_NAME_FORMAT "nethernet-w%u"

struct nethernet_worker {
    nethernet_mpsc_queue mailbox;
    nethernet_allocator allocator;
    const nethernet_log_categories *log;
    uint32_t index;
    nethernet_event_loop *loop;
    nethernet_timer_wheel timers;
    nethernet_worker_operation *operations;
    nethernet_thread *thread;
    nethernet_atomic_u32 stopping;
    nethernet_atomic_u64 running_thread;
    nethernet_atomic_u64 tasks_executed;
};

nethernet_status nethernet_worker_create(const nethernet_allocator *allocator, const nethernet_log_categories *log,
                                         const uint32_t index, nethernet_worker **out_worker)
{
    *out_worker = NULL;
    nethernet_worker *worker = nethernet_allocate_zeroed(allocator, sizeof(*worker), alignof(nethernet_worker));

    if (worker == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    worker->allocator = *allocator;
    worker->log = log;
    worker->index = index;
    nethernet_mpsc_queue_init(&worker->mailbox);
    nethernet_timer_wheel_init(&worker->timers, nethernet_monotonic_clock_now_ms());
    nethernet_atomic_u32_store(&worker->stopping, 0);
    nethernet_atomic_u64_store(&worker->running_thread, 0);
    nethernet_atomic_u64_store(&worker->tasks_executed, 0);

    const nethernet_status status = nethernet_event_loop_create(&worker->allocator, &worker->loop);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, worker, sizeof(*worker));

        return status;
    }

    *out_worker = worker;

    return NETHERNET_STATUS_OK;
}

static uint32_t worker_execute_tasks(nethernet_worker *worker)
{
    uint32_t executed = 0;

    while (executed < NETHERNET_WORKER_TASK_BATCH) {
        nethernet_mpsc_node *node = nethernet_mpsc_queue_pop(&worker->mailbox);

        if (node == NULL) {
            break;
        }

        nethernet_worker_task *task = (nethernet_worker_task *)node;
        task->run(task, worker);
        executed++;
    }

    if (executed != 0) {
        nethernet_atomic_u64_fetch_add(&worker->tasks_executed, executed);
    }

    return executed;
}

static uint32_t worker_wait_budget(nethernet_worker *worker, const uint32_t timeout_ms)
{
    if (!nethernet_mpsc_queue_is_empty(&worker->mailbox)) {
        return 0;
    }

    const uint64_t next = nethernet_timer_wheel_next_deadline(&worker->timers);

    if (next == UINT64_MAX) {
        return timeout_ms;
    }

    const uint64_t now = nethernet_monotonic_clock_now_ms();

    if (next <= now) {
        return 0;
    }

    const uint64_t until_timer = next - now;

    return until_timer < timeout_ms ? (uint32_t)until_timer : timeout_ms;
}

nethernet_status nethernet_worker_run_once(nethernet_worker *worker, const uint32_t timeout_ms)
{
    nethernet_atomic_u64_store(&worker->running_thread, nethernet_thread_current_id());

    /* A post after this point wakes the loop again; one before it is seen by the budget check. */
    nethernet_event_loop_prepare_wait(worker->loop);
    const nethernet_status status = nethernet_event_loop_wait(worker->loop, worker_wait_budget(worker, timeout_ms));
    nethernet_timer_wheel_advance(&worker->timers, nethernet_monotonic_clock_now_ms());
    worker_execute_tasks(worker);

    return status;
}

static void worker_report_wait_failure(const nethernet_worker *worker)
{
    NETHERNET_LOG_FIELDS(nethernet_worker_log_category(worker, NETHERNET_LOG_RUNTIME),
                         NETHERNET_LOG_LEVEL_ERROR, "event loop wait failed",
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_WORKER, worker->index));
}

static void worker_thread_entry(void *argument)
{
    nethernet_worker *worker = argument;

    while (nethernet_atomic_u32_load(&worker->stopping) == 0) {
        if (nethernet_worker_run_once(worker, NETHERNET_EVENT_LOOP_WAIT_FOREVER) != NETHERNET_STATUS_OK) {
            worker_report_wait_failure(worker);
        }
    }
}

nethernet_status nethernet_worker_start(nethernet_worker *worker)
{
    char name[16];
    (void)snprintf(name, sizeof(name), WORKER_THREAD_NAME_FORMAT, worker->index);

    return nethernet_thread_start(&worker->allocator, name, worker_thread_entry, worker, &worker->thread);
}

void nethernet_worker_stop(nethernet_worker *worker)
{
    if (worker->thread == NULL) {
        return;
    }

    nethernet_atomic_u32_store(&worker->stopping, 1);
    nethernet_event_loop_wake(worker->loop);
    nethernet_thread_join(worker->thread);
    worker->thread = NULL;
    nethernet_atomic_u64_store(&worker->running_thread, 0);
}

bool nethernet_worker_drain(nethernet_worker *worker)
{
    nethernet_atomic_u64_store(&worker->running_thread, nethernet_thread_current_id());
    const uint32_t executed = worker_execute_tasks(worker);
    nethernet_atomic_u64_store(&worker->running_thread, 0);

    return executed != 0;
}

void nethernet_worker_track(nethernet_worker *worker, nethernet_worker_operation *operation,
                            void (*abort)(nethernet_worker_operation *operation))
{
    operation->abort = abort;
    operation->previous = NULL;
    operation->next = worker->operations;

    if (worker->operations != NULL) {
        worker->operations->previous = operation;
    }

    worker->operations = operation;
}

void nethernet_worker_untrack(nethernet_worker *worker, nethernet_worker_operation *operation)
{
    if (operation->abort == NULL) {
        return;
    }

    if (operation->previous != NULL) {
        operation->previous->next = operation->next;
    } else {
        worker->operations = operation->next;
    }

    if (operation->next != NULL) {
        operation->next->previous = operation->previous;
    }

    *operation = (nethernet_worker_operation){0};
}

bool nethernet_worker_abort_operations(nethernet_worker *worker)
{
    const bool found = worker->operations != NULL;

    nethernet_atomic_u64_store(&worker->running_thread, nethernet_thread_current_id());

    while (worker->operations != NULL) {
        nethernet_worker_operation *const operation = worker->operations;
        void (*const abort)(nethernet_worker_operation *operation) = operation->abort;

        nethernet_worker_untrack(worker, operation);
        abort(operation);
    }

    nethernet_atomic_u64_store(&worker->running_thread, 0);

    return found;
}

void nethernet_worker_destroy(nethernet_worker *worker)
{
    if (worker == NULL) {
        return;
    }

    nethernet_worker_stop(worker);
    nethernet_event_loop_destroy(worker->loop);
    const nethernet_allocator allocator = worker->allocator;
    nethernet_release(&allocator, worker, sizeof(*worker));
}

void nethernet_worker_post(nethernet_worker *worker, nethernet_worker_task *task)
{
    nethernet_mpsc_queue_push(&worker->mailbox, &task->node);
    nethernet_event_loop_wake(worker->loop);
}

bool nethernet_worker_is_current(const nethernet_worker *worker)
{
    return nethernet_atomic_u64_load(&worker->running_thread) == nethernet_thread_current_id();
}

nethernet_event_loop *nethernet_worker_loop(const nethernet_worker *worker)
{
    return worker->loop;
}

nethernet_timer_wheel *nethernet_worker_timers(nethernet_worker *worker)
{
    return &worker->timers;
}

uint64_t nethernet_worker_now_ms(const nethernet_worker *worker)
{
    return nethernet_timer_wheel_now(&worker->timers);
}

nethernet_log_category *nethernet_worker_log_category(const nethernet_worker *worker,
                                                      const nethernet_log_category_id id)
{
    return nethernet_log_categories_get(worker->log, id);
}

uint64_t nethernet_worker_tasks_executed(const nethernet_worker *worker)
{
    return nethernet_atomic_u64_load(&worker->tasks_executed);
}
