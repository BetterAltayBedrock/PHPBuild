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
 * @file tcp_listener.h
 * @brief Non-blocking TCP listener that hands accepted connections to its owner.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_TCP_LISTENER_TCP_LISTENER_H
#define NETHERNET_PLATFORM_NET_TCP_LISTENER_TCP_LISTENER_H

#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"
#include "platform/net/event_loop/event_loop.h"
#include "platform/net/tcp_stream/tcp_stream.h"

/** @brief TCP listener owned by one event loop. */
typedef struct nethernet_tcp_listener nethernet_tcp_listener;

/**
 * @brief Receives an accepted connection.
 *
 * The handler takes ownership of @p stream and must call nethernet_tcp_stream_attach() or
 * nethernet_tcp_stream_close() before returning; otherwise the stream is closed. It may also close the
 * listener.
 *
 * @param context Value given to nethernet_tcp_listener_open().
 * @param stream  Open stream without callbacks.
 */
typedef void (*nethernet_tcp_accept_handler)(void *context, nethernet_tcp_stream *stream);

/**
 * @brief Opens a listener bound to an address.
 *
 * IPv6 listeners also accept IPv4 connections.
 *
 * @param loop         Loop that drives the listener and its streams.
 * @param bind_address Local address; port zero selects a free port.
 * @param backlog      Connections the system may hold before they are accepted.
 * @param handler      Receiver of accepted connections.
 * @param context      Argument of @p handler.
 * @param out_listener Receives the listener, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_ADDRESS_IN_USE,
 *         NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_tcp_listener_open(nethernet_event_loop *loop, const nethernet_address *bind_address,
                                             uint32_t backlog, nethernet_tcp_accept_handler handler, void *context,
                                             nethernet_tcp_listener **out_listener);

/**
 * @brief Returns the bound address, with the port chosen by the system when zero was requested.
 *
 * @param listener    Open listener.
 * @param out_address Receives the address.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_tcp_listener_local_address(const nethernet_tcp_listener *listener,
                                                      nethernet_address *out_address);

/**
 * @brief Stops accepting. Streams accepted earlier stay open.
 *
 * @param listener Listener to close; null is ignored.
 */
void nethernet_tcp_listener_close(nethernet_tcp_listener *listener);

#endif /* NETHERNET_PLATFORM_NET_TCP_LISTENER_TCP_LISTENER_H */
