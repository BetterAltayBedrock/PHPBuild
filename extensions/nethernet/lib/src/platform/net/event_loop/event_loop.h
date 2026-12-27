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
 * @file event_loop.h
 * @brief Per-worker event loop: waits for socket activity and cross-thread wake-ups.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_H
#define NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_H

#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/**
 * @brief Event loop: epoll on Linux, an I/O completion port on Windows.
 *
 * Sockets opened on a loop deliver their callbacks from nethernet_event_loop_wait(). A loop is used by
 * one thread; only nethernet_event_loop_wake() may be called from others.
 */
typedef struct nethernet_event_loop nethernet_event_loop;

/** @brief Wait duration meaning "until an event arrives". */
#define NETHERNET_EVENT_LOOP_WAIT_FOREVER UINT32_MAX

/**
 * @brief Object whose memory is released after the current dispatch round.
 *
 * Closed sockets retire themselves this way because events for them may still be queued in the
 * batch being dispatched.
 */
typedef struct nethernet_event_loop_retirement {
    struct nethernet_event_loop_retirement *next;                        /**< Managed by the loop. */
    void (*release)(struct nethernet_event_loop_retirement *retirement); /**< Frees the object. */
} nethernet_event_loop_retirement;

/**
 * @brief Creates a loop.
 *
 * @param allocator Provider of the loop and of every socket opened on it; must outlive the loop.
 * @param out_loop  Receives the loop, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_event_loop_create(const nethernet_allocator *allocator, nethernet_event_loop **out_loop);

/**
 * @brief Releases retired objects and frees the loop.
 *
 * @param loop Loop to destroy; every socket opened on it must be closed. Null is ignored.
 */
void nethernet_event_loop_destroy(nethernet_event_loop *loop);

/**
 * @brief Forgets earlier wake-ups before the owner checks its own queues and waits.
 *
 * A wake-up requested after this call always interrupts the next wait, so work queued between the check
 * and the wait is never missed.
 *
 * @param loop Loop.
 */
void nethernet_event_loop_prepare_wait(nethernet_event_loop *loop);

/**
 * @brief Waits for events and dispatches them, then releases retired objects.
 *
 * @param loop       Loop.
 * @param timeout_ms Longest wait; zero polls, NETHERNET_EVENT_LOOP_WAIT_FOREVER waits without limit.
 * @return NETHERNET_STATUS_OK, also on timeout and wake-up, or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_event_loop_wait(nethernet_event_loop *loop, uint32_t timeout_ms);

/**
 * @brief Makes a current or the next nethernet_event_loop_wait() return promptly.
 *
 * @param loop Loop.
 * @note Thread-safe.
 */
void nethernet_event_loop_wake(nethernet_event_loop *loop);

/**
 * @brief Schedules an object for release after the current dispatch round.
 *
 * @param loop       Loop.
 * @param retirement Record embedded in the object; its release function must be set.
 */
void nethernet_event_loop_retire(nethernet_event_loop *loop, nethernet_event_loop_retirement *retirement);

/** @brief Returns the provider given at creation. */
const nethernet_allocator *nethernet_event_loop_allocator(const nethernet_event_loop *loop);

#endif /* NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_H */
