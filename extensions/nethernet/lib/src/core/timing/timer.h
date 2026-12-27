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
 * @brief Timer record scheduled on a nethernet_timer_wheel.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_TIMING_TIMER_H
#define NETHERNET_CORE_TIMING_TIMER_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Deadline value of a timer that is stopped or has nothing scheduled. */
#define NETHERNET_NO_DEADLINE UINT64_MAX

typedef struct nethernet_timer nethernet_timer;
typedef struct nethernet_timer_list nethernet_timer_list;

/**
 * @brief Called when a timer expires.
 *
 * @param timer   Expired timer; no longer armed, so the handler may arm it again.
 * @param context Value given to nethernet_timer_init().
 */
typedef void (*nethernet_timer_handler)(nethernet_timer *timer, void *context);

/**
 * @brief Timer embedded in the object it serves.
 *
 * Fields are managed by the timer wheel; read them through the functions below.
 */
struct nethernet_timer {
    nethernet_timer *next;           /**< Next timer in the same list. */
    nethernet_timer *previous;       /**< Previous timer in the same list. */
    nethernet_timer_list *list;      /**< List holding the timer while armed. */
    uint64_t deadline_ms;            /**< Expiry time on the wheel clock. */
    nethernet_timer_handler handler; /**< Function called on expiry. */
    void *context;                   /**< Argument of @ref handler. */
};

/**
 * @brief Prepares a disarmed timer.
 *
 * @param timer   Timer to initialize.
 * @param handler Function called on expiry.
 * @param context Argument of @p handler.
 */
void nethernet_timer_init(nethernet_timer *timer, nethernet_timer_handler handler, void *context);

/** @brief Returns true while the timer waits to expire. */
bool nethernet_timer_is_armed(const nethernet_timer *timer);

/** @brief Returns the expiry time of the last arming, in wheel milliseconds. */
uint64_t nethernet_timer_deadline(const nethernet_timer *timer);

#endif /* NETHERNET_CORE_TIMING_TIMER_H */
