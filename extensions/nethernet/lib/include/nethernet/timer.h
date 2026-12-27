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
 * @file timer.h
 * @brief Timers of a caller-driven runtime: callbacks at a monotonic time, run by nethernet_runtime_poll().
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TIMER_H
#define NETHERNET_TIMER_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/linkage.h"
#include "nethernet/runtime.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Opaque timer handle. */
typedef struct nethernet_runtime_timer nethernet_runtime_timer;

/**
 * @brief Called once when a started timer reaches its time.
 *
 * @param timer Timer; it is stopped, so the function may start it again or destroy it.
 * @param user  Value given to nethernet_runtime_timer_create().
 */
typedef void (*nethernet_runtime_timer_function)(nethernet_runtime_timer *timer, void *user);

/**
 * @brief Creates a stopped timer.
 *
 * @param runtime   Caller-driven runtime (worker_count zero).
 * @param function  Called when the timer fires.
 * @param user      Passed to @p function.
 * @param out_timer Receives the timer.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_INVALID_STATE for a runtime with
 * workers or
 *         NETHERNET_STATUS_OUT_OF_MEMORY.
 * @note Every timer function is called on the thread that calls nethernet_runtime_poll().
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_runtime_timer_create(
    nethernet_runtime *runtime, nethernet_runtime_timer_function function, void *user,
    nethernet_runtime_timer **out_timer);

/**
 * @brief Starts a timer, or moves it when it is already started.
 *
 * @param timer    Timer.
 * @param delay_ms Milliseconds from now; the timer fires at the earliest one millisecond after the current one.
 */
NETHERNET_API void nethernet_runtime_timer_start(nethernet_runtime_timer *timer, uint64_t delay_ms);

/**
 * @brief Starts a timer at a time of nethernet_runtime_now_ms(); a time already past fires it one millisecond later.
 *
 * @param timer       Timer.
 * @param deadline_ms Monotonic time in milliseconds.
 */
NETHERNET_API void nethernet_runtime_timer_start_at(nethernet_runtime_timer *timer, uint64_t deadline_ms);

/** @brief Stops a timer; does nothing when it is stopped. */
NETHERNET_API void nethernet_runtime_timer_stop(nethernet_runtime_timer *timer);

/** @brief Returns true while the timer is started. */
NETHERNET_API bool nethernet_runtime_timer_active(const nethernet_runtime_timer *timer);

/** @brief Returns the time the timer fires at, or UINT64_MAX when it is stopped. */
NETHERNET_API uint64_t nethernet_runtime_timer_deadline(const nethernet_runtime_timer *timer);

/** @brief Stops and frees a timer; null is ignored. Allowed from its own function; required before the runtime is
 *         destroyed. */
NETHERNET_API void nethernet_runtime_timer_destroy(nethernet_runtime_timer *timer);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_TIMER_H */
