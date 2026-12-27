/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file event_loop_os.h
 * @brief Event loop record and the functions each platform variant provides.
 */

#ifndef NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_OS_H
#define NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_OS_H

#include "core/concurrency/atomic.h"
#include "platform/net/event_loop/event_loop.h"

/** @brief Platform state of a loop, defined by the variant. */
typedef struct nethernet_event_loop_os nethernet_event_loop_os;

/** @brief Loop record shared by event_loop.c and its platform variant. */
struct nethernet_event_loop {
    nethernet_allocator allocator;            /**< Provider of the loop and its sockets. */
    nethernet_event_loop_retirement *retired; /**< Objects waiting for release. */
    nethernet_event_loop_os *os;              /**< Platform state. */
    nethernet_atomic_u32 wake_pending;        /**< Set while a wake-up is queued, to coalesce them. */
};

/** @brief Creates the platform state and stores it in @p loop->os. */
nethernet_status nethernet_event_loop_os_create(nethernet_event_loop *loop);

/** @brief Delivers the completions of operations that closed objects left in flight, so that they retire. */
void nethernet_event_loop_os_drain(nethernet_event_loop *loop);

/** @brief Frees the platform state. */
void nethernet_event_loop_os_destroy(nethernet_event_loop *loop);

/** @brief Waits for and dispatches platform events. */
nethernet_status nethernet_event_loop_os_wait(nethernet_event_loop *loop, uint32_t timeout_ms);

/** @brief Interrupts a platform wait. Thread-safe. */
void nethernet_event_loop_os_wake(nethernet_event_loop *loop);

#endif /* NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_OS_H */
