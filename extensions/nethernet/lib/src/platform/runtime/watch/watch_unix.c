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
 * @file watch_unix.c
 * @brief Watches on Linux: epoll for the descriptors it accepts, a timer due in every poll for regular files.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <errno.h>
#include <limits.h>
#include <stdalign.h>

#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer.h"
#include "core/timing/timer_wheel.h"
#include "platform/net/event_loop/event_loop.h"
#include "platform/net/event_loop/event_loop_unix.h"
#include "platform/runtime/watch/watch_os.h"

struct nethernet_watch_os {
    nethernet_poll_watch poll;                  /**< Receiver of epoll readiness. */
    nethernet_timer always;                     /**< Due in every poll for a descriptor epoll refuses. */
    nethernet_event_loop_retirement retirement; /**< Frees the watch once the batch being dispatched is over. */
    nethernet_watch *watch;                     /**< Owner. */
    bool registered;                            /**< The descriptor is in the epoll set. */
    bool always_ready;                          /**< epoll refused the descriptor: a regular file, always ready. */
    bool closed;                                /**< Destroyed; events still in the batch are ignored. */
};

static uint32_t watch_unix_poll_interest(const uint32_t interest)
{
    uint32_t poll = 0;

    if ((interest & NETHERNET_WATCH_READABLE) != 0) {
        poll |= NETHERNET_POLL_READABLE;
    }

    if ((interest & NETHERNET_WATCH_WRITABLE) != 0) {
        poll |= NETHERNET_POLL_WRITABLE;
    }

    return poll;
}

static void watch_unix_ready(nethernet_poll_watch *poll, const uint32_t events)
{
    nethernet_watch_os *const os = NETHERNET_CONTAINER_OF(poll, nethernet_watch_os, poll);
    uint32_t ready = 0;

    if (os->closed) {
        return;
    }

    /* A hang-up or an error is what a read or a write would find next, as select() reports it. */
    if ((events & (NETHERNET_POLL_HANGUP | NETHERNET_POLL_ERROR)) != 0) {
        ready = NETHERNET_WATCH_READABLE | NETHERNET_WATCH_WRITABLE;
    }

    if ((events & NETHERNET_POLL_READABLE) != 0) {
        ready |= NETHERNET_WATCH_READABLE;
    }

    if ((events & NETHERNET_POLL_WRITABLE) != 0) {
        ready |= NETHERNET_WATCH_WRITABLE;
    }

    nethernet_watch_report(os->watch, ready);
}

static void watch_unix_arm_always(nethernet_watch_os *os)
{
    nethernet_timer_wheel_arm(nethernet_worker_timers(os->watch->worker), &os->always,
                              nethernet_monotonic_clock_now_ms());
}

static void watch_unix_always(nethernet_timer *timer, void *context)
{
    nethernet_watch_os *const os = context;

    (void)timer;

    /* Armed again first: the function may pause or destroy the watch. */
    watch_unix_arm_always(os);
    nethernet_watch_report(os->watch, NETHERNET_WATCH_READABLE | NETHERNET_WATCH_WRITABLE);
}

static void watch_unix_release(nethernet_event_loop_retirement *retirement)
{
    nethernet_watch_os *const os = NETHERNET_CONTAINER_OF(retirement, nethernet_watch_os, retirement);
    nethernet_watch *const watch = os->watch;
    const nethernet_allocator *const allocator = watch->allocator;

    nethernet_release(allocator, os, sizeof(*os));
    nethernet_release(allocator, watch, sizeof(*watch));
}

nethernet_status nethernet_watch_os_open(nethernet_watch *watch)
{
    if (watch->handle > (nethernet_os_handle)INT_MAX) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_watch_os *const os = nethernet_allocate_zeroed(watch->allocator, sizeof(*os),
                                                             alignof(nethernet_watch_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->poll.on_ready = watch_unix_ready;
    os->retirement.release = watch_unix_release;
    os->watch = watch;
    nethernet_timer_init(&os->always, watch_unix_always, os);
    watch->os = os;

    return NETHERNET_STATUS_OK;
}

static nethernet_status watch_unix_register(nethernet_watch *watch, nethernet_watch_os *os, nethernet_event_loop *loop,
                                            const int fd)
{
    const uint32_t poll = watch_unix_poll_interest(watch->interest);

    if (os->registered) {
        return nethernet_event_loop_unix_modify(loop, fd, poll, &os->poll);
    }

    if (nethernet_event_loop_unix_watch(loop, fd, poll, &os->poll) == NETHERNET_STATUS_OK) {
        os->registered = true;

        return NETHERNET_STATUS_OK;
    }

    if (errno == EPERM) {
        os->always_ready = true;
        watch_unix_arm_always(os);

        return NETHERNET_STATUS_OK;
    }

    return errno == EBADF ? NETHERNET_STATUS_INVALID_ARGUMENT : NETHERNET_STATUS_SYSTEM_FAILURE;
}

nethernet_status nethernet_watch_os_apply(nethernet_watch *watch)
{
    nethernet_watch_os *const os = watch->os;
    nethernet_event_loop *const loop = nethernet_worker_loop(watch->worker);
    const int fd = (int)watch->handle;

    if (os->always_ready) {
        if (watch->interest != 0) {
            watch_unix_arm_always(os);
        } else {
            nethernet_timer_wheel_cancel(nethernet_worker_timers(watch->worker), &os->always);
        }

        return NETHERNET_STATUS_OK;
    }

    if (watch->interest == 0) {
        if (os->registered) {
            nethernet_event_loop_unix_unwatch(loop, fd);
            os->registered = false;
        }

        return NETHERNET_STATUS_OK;
    }

    return watch_unix_register(watch, os, loop, fd);
}

void nethernet_watch_os_close(nethernet_watch *watch)
{
    nethernet_watch_os *const os = watch->os;
    nethernet_event_loop *const loop = nethernet_worker_loop(watch->worker);

    if (os->registered) {
        nethernet_event_loop_unix_unwatch(loop, (int)watch->handle);
        os->registered = false;
    }

    nethernet_timer_wheel_cancel(nethernet_worker_timers(watch->worker), &os->always);
    os->closed = true;
    nethernet_event_loop_retire(loop, &os->retirement);
}

void nethernet_watch_host_destroy(nethernet_watch_host *host, const nethernet_allocator *allocator)
{
    (void)host;
    (void)allocator;
}
