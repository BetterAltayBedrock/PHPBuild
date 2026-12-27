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
 * @file timer_wheel.h
 * @brief Hierarchical timer wheel with O(1) arm and cancel and millisecond resolution.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_TIMING_TIMER_WHEEL_H
#define NETHERNET_CORE_TIMING_TIMER_WHEEL_H

#include <stdint.h>

#include "core/timing/timer.h"

/** @brief Number of wheel levels. */
#define NETHERNET_TIMER_WHEEL_LEVELS 4

/** @brief Slots per level; each level spans 64 times the slot width of the level below. */
#define NETHERNET_TIMER_WHEEL_SLOTS 64

/** @brief Doubly linked list of timers. */
struct nethernet_timer_list {
    nethernet_timer *first; /**< First timer, or null. */
    uint8_t level;          /**< Wheel level of the list; NETHERNET_TIMER_WHEEL_LEVELS for a firing list. */
    uint8_t slot;           /**< Slot index within the level. */
};

/**
 * @brief Timer wheel owned by one worker.
 *
 * Level 0 holds timers due within 64 ms, level 1 within 4 s, level 2 within 4.4 min and level 3
 * within 4.7 h; later deadlines wait in level 3 and are placed again as time passes. Not
 * synchronized.
 */
typedef struct nethernet_timer_wheel {
    nethernet_timer_list slots[NETHERNET_TIMER_WHEEL_LEVELS][NETHERNET_TIMER_WHEEL_SLOTS]; /**< Timer lists. */
    uint64_t occupied[NETHERNET_TIMER_WHEEL_LEVELS]; /**< Bit per slot that holds at least one timer. */
    uint64_t now_ms;                                 /**< Last processed millisecond. */
    uint32_t armed_count;                            /**< Timers currently armed. */
} nethernet_timer_wheel;

/**
 * @brief Initializes an empty wheel.
 *
 * @param wheel  Wheel to initialize.
 * @param now_ms Current time of the wheel clock.
 */
void nethernet_timer_wheel_init(nethernet_timer_wheel *wheel, uint64_t now_ms);

/**
 * @brief Schedules a timer, replacing its previous deadline when already armed.
 *
 * @param wheel       Wheel.
 * @param timer       Initialized timer.
 * @param deadline_ms Expiry time; a time not after the wheel time expires on the next millisecond.
 */
void nethernet_timer_wheel_arm(nethernet_timer_wheel *wheel, nethernet_timer *timer, uint64_t deadline_ms);

/**
 * @brief Disarms a timer; does nothing when it is not armed.
 *
 * @param wheel Wheel that holds the timer.
 * @param timer Timer to disarm.
 */
void nethernet_timer_wheel_cancel(nethernet_timer_wheel *wheel, nethernet_timer *timer);

/**
 * @brief Moves the wheel time forward and runs the handlers of the timers that expire.
 *
 * Handlers run in deadline order and may arm or cancel any timer of the wheel.
 *
 * @param wheel  Wheel.
 * @param now_ms New time; earlier values are ignored.
 */
void nethernet_timer_wheel_advance(nethernet_timer_wheel *wheel, uint64_t now_ms);

/**
 * @brief Returns a time at which nethernet_timer_wheel_advance() has work to do.
 *
 * @param wheel Wheel.
 * @return A time after the wheel time and not after the earliest deadline, or UINT64_MAX when no
 *         timer is armed.
 */
uint64_t nethernet_timer_wheel_next_deadline(const nethernet_timer_wheel *wheel);

/** @brief Returns the wheel time; during a handler, the deadline being processed. */
uint64_t nethernet_timer_wheel_now(const nethernet_timer_wheel *wheel);

/** @brief Returns the number of armed timers. */
uint32_t nethernet_timer_wheel_armed_count(const nethernet_timer_wheel *wheel);

#endif /* NETHERNET_CORE_TIMING_TIMER_WHEEL_H */
