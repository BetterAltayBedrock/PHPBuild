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
 * @file runtime_timer.c
 * @brief Timers of a caller-driven runtime on the timer wheel of its loop.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/timer.h"

#include <stdalign.h>

#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer.h"
#include "core/timing/timer_wheel.h"
#include "platform/runtime/runtime_access.h"

struct nethernet_runtime_timer {
    nethernet_timer timer;                     /**< Entry of the wheel. */
    nethernet_worker *worker;                  /**< Loop of the runtime. */
    const nethernet_allocator *allocator;      /**< Provider of the timer. */
    nethernet_runtime_timer_function function; /**< Called on expiry. */
    void *user;                                /**< Passed to @c function. */
};

static void runtime_timer_expired(nethernet_timer *timer, void *context)
{
    nethernet_runtime_timer *const owner = context;

    (void)timer;
    owner->function(owner, owner->user);
}

nethernet_status nethernet_runtime_timer_create(nethernet_runtime *runtime, nethernet_runtime_timer_function function,
                                                void *user, nethernet_runtime_timer **out_timer)
{
    if (runtime == NULL || function == NULL || out_timer == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_timer = NULL;

    if (!nethernet_runtime_caller_driven(runtime)) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    const nethernet_allocator *const allocator = nethernet_runtime_allocator(runtime);
    nethernet_runtime_timer *const timer = nethernet_allocate_zeroed(allocator, sizeof(*timer),
                                                                     alignof(nethernet_runtime_timer));

    if (timer == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    timer->worker = nethernet_runtime_worker_at(runtime, 0);
    timer->allocator = allocator;
    timer->function = function;
    timer->user = user;
    nethernet_timer_init(&timer->timer, runtime_timer_expired, timer);
    *out_timer = timer;

    return NETHERNET_STATUS_OK;
}

void nethernet_runtime_timer_start_at(nethernet_runtime_timer *timer, const uint64_t deadline_ms)
{
    if (timer != NULL) {
        nethernet_timer_wheel_arm(nethernet_worker_timers(timer->worker), &timer->timer, deadline_ms);
    }
}

void nethernet_runtime_timer_start(nethernet_runtime_timer *timer, const uint64_t delay_ms)
{
    if (timer == NULL) {
        return;
    }

    const uint64_t now = nethernet_monotonic_clock_now_ms();

    nethernet_runtime_timer_start_at(timer, delay_ms > UINT64_MAX - now ? UINT64_MAX - 1U : now + delay_ms);
}

void nethernet_runtime_timer_stop(nethernet_runtime_timer *timer)
{
    if (timer != NULL) {
        nethernet_timer_wheel_cancel(nethernet_worker_timers(timer->worker), &timer->timer);
    }
}

bool nethernet_runtime_timer_active(const nethernet_runtime_timer *timer)
{
    return timer != NULL && nethernet_timer_is_armed(&timer->timer);
}

uint64_t nethernet_runtime_timer_deadline(const nethernet_runtime_timer *timer)
{
    return nethernet_runtime_timer_active(timer) ? nethernet_timer_deadline(&timer->timer) : UINT64_MAX;
}

void nethernet_runtime_timer_destroy(nethernet_runtime_timer *timer)
{
    if (timer == NULL) {
        return;
    }

    nethernet_runtime_timer_stop(timer);
    nethernet_release(timer->allocator, timer, sizeof(*timer));
}
