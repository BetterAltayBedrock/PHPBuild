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
 * @file event_loop_unix.h
 * @brief Readiness interface of the Linux event loop, used by the Linux socket variants.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_UNIX_H
#define NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_UNIX_H

#include <stdint.h>

#include "platform/net/event_loop/event_loop.h"

#define NETHERNET_POLL_READABLE 0x1u /**< Data or a connection can be read. */
#define NETHERNET_POLL_WRITABLE 0x2u /**< Data can be written without blocking. */
#define NETHERNET_POLL_HANGUP   0x4u /**< The peer closed its side. */
#define NETHERNET_POLL_ERROR    0x8u /**< The socket has a pending error. */

/** @brief Readiness receiver embedded in a socket record. */
typedef struct nethernet_poll_watch {
    /**
     * @brief Called with the ready conditions of the watched descriptor.
     *
     * @param watch  This record.
     * @param events Combination of NETHERNET_POLL_* flags.
     */
    void (*on_ready)(struct nethernet_poll_watch *watch, uint32_t events);
} nethernet_poll_watch;

/**
 * @brief Starts watching a descriptor.
 *
 * @param loop     Loop.
 * @param fd       Non-blocking descriptor.
 * @param interest NETHERNET_POLL_READABLE and/or NETHERNET_POLL_WRITABLE.
 * @param watch    Receiver; must stay valid until the owner retires.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_event_loop_unix_watch(nethernet_event_loop *loop, int fd, uint32_t interest,
                                                 nethernet_poll_watch *watch);

/** @brief Changes the conditions watched for a descriptor. */
nethernet_status nethernet_event_loop_unix_modify(nethernet_event_loop *loop, int fd, uint32_t interest,
                                                  nethernet_poll_watch *watch);

/** @brief Stops watching a descriptor; call before closing it. */
void nethernet_event_loop_unix_unwatch(nethernet_event_loop *loop, int fd);

/**
 * @brief Maps an errno value from a socket call to a status.
 *
 * @param error errno value.
 * @return Matching status; NETHERNET_STATUS_SYSTEM_FAILURE when no closer status exists.
 */
nethernet_status nethernet_event_loop_unix_status_from_errno(int error);

#endif /* NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_UNIX_H */
