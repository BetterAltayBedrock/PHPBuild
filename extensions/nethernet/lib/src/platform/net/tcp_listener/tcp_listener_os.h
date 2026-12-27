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
 * @file tcp_listener_os.h
 * @brief TCP listener record, the functions each platform variant provides and the hooks they call back.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_TCP_LISTENER_TCP_LISTENER_OS_H
#define NETHERNET_PLATFORM_NET_TCP_LISTENER_TCP_LISTENER_OS_H

#include <stdbool.h>

#include "platform/net/socket_address/socket_address.h"
#include "platform/net/tcp_listener/tcp_listener.h"

/** @brief Platform state of a listener, defined by the variant. */
typedef struct nethernet_tcp_listener_os nethernet_tcp_listener_os;

/** @brief Listener record shared by tcp_listener.c and its platform variant. */
struct nethernet_tcp_listener {
    nethernet_event_loop *loop;                 /**< Loop that drives the listener. */
    nethernet_tcp_accept_handler handler;       /**< Receiver of accepted connections. */
    void *context;                              /**< Argument of @ref handler. */
    nethernet_address_family family;            /**< Family of the platform socket. */
    bool closed;                                /**< Set by nethernet_tcp_listener_close(). */
    nethernet_event_loop_retirement retirement; /**< Deferred release record. */
    nethernet_tcp_listener_os *os;              /**< Platform state. */
};

/** @brief Creates, binds and starts the platform listening socket. */
nethernet_status nethernet_tcp_listener_os_open(nethernet_tcp_listener *listener,
                                                const nethernet_socket_address *bind_address, uint32_t backlog);

/** @brief Reads the bound address. */
nethernet_status nethernet_tcp_listener_os_local_address(const nethernet_tcp_listener *listener,
                                                         nethernet_socket_address *out_address);

/** @brief Closes the platform socket and calls nethernet_tcp_listener_retire() once nothing refers to it. */
void nethernet_tcp_listener_os_close(nethernet_tcp_listener *listener);

/** @brief Frees the platform state. */
void nethernet_tcp_listener_os_free(nethernet_tcp_listener *listener);

/** @brief Passes an accepted stream to the handler and closes it if the handler left it unattached. */
void nethernet_tcp_listener_deliver(nethernet_tcp_listener *listener, nethernet_tcp_stream *stream);

/** @brief Schedules the release of a closed listener after the current dispatch round. */
void nethernet_tcp_listener_retire(nethernet_tcp_listener *listener);

#endif /* NETHERNET_PLATFORM_NET_TCP_LISTENER_TCP_LISTENER_OS_H */
