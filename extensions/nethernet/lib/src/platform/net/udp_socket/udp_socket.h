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
 * @file udp_socket.h
 * @brief Non-blocking UDP socket whose datagrams are delivered by an event loop.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_UDP_SOCKET_UDP_SOCKET_H
#define NETHERNET_PLATFORM_NET_UDP_SOCKET_UDP_SOCKET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"
#include "platform/net/event_loop/event_loop.h"

/** @brief UDP socket owned by one event loop. */
typedef struct nethernet_udp_socket nethernet_udp_socket;

/** @brief Default largest datagram delivered; larger datagrams are discarded on arrival. */
#define NETHERNET_UDP_RECEIVE_CAPACITY ((size_t)2048)

/** @brief Largest datagram a socket can be configured to deliver. */
#define NETHERNET_UDP_RECEIVE_CAPACITY_LIMIT ((size_t)65535)

/**
 * @brief Receives one datagram.
 *
 * @param context Value given to nethernet_udp_socket_open().
 * @param source  Sender; IPv4 senders on a dual-stack socket appear as IPv4.
 * @param data    Payload, valid during the call.
 * @param size    Payload size.
 * @note The handler may close the socket; no further datagrams are delivered afterwards.
 */
typedef void (*nethernet_udp_receive_handler)(void *context, const nethernet_address *source, const uint8_t *data,
                                              size_t size);

/** @brief Socket options. Initialize with nethernet_udp_socket_options_init(). */
typedef struct nethernet_udp_socket_options {
    bool broadcast;                /**< Allow sending to broadcast addresses. Default false. */
    bool dual_stack;               /**< An IPv6 socket also serves IPv4. Default true. */
    uint32_t receive_buffer_bytes; /**< Kernel receive buffer; zero keeps the system value. Default 0. */
    uint32_t send_buffer_bytes;    /**< Kernel send buffer; zero keeps the system value. Default 0. */
    uint32_t datagram_capacity;    /**< Largest datagram delivered, up to NETHERNET_UDP_RECEIVE_CAPACITY_LIMIT; sockets
                                        above the default receive fewer datagrams per batch. Default
                                        NETHERNET_UDP_RECEIVE_CAPACITY. */
} nethernet_udp_socket_options;

/**
 * @brief Fills options with the documented defaults.
 *
 * @param options Options to initialize.
 */
void nethernet_udp_socket_options_init(nethernet_udp_socket_options *options);

/**
 * @brief Opens a socket bound to an address and starts receiving.
 *
 * @param loop         Loop that delivers the datagrams.
 * @param bind_address Local address; port zero selects a free port.
 * @param options      Socket options.
 * @param handler      Datagram receiver.
 * @param context      Argument of @p handler.
 * @param out_socket   Receives the socket, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_ADDRESS_IN_USE,
 *         NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_udp_socket_open(nethernet_event_loop *loop, const nethernet_address *bind_address,
                                           const nethernet_udp_socket_options *options,
                                           nethernet_udp_receive_handler handler, void *context,
                                           nethernet_udp_socket **out_socket);

/**
 * @brief Sends one datagram without waiting.
 *
 * @param socket      Open socket.
 * @param destination Receiver.
 * @param data        Payload; may be null when @p size is zero.
 * @param size        Payload size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_WOULD_BLOCK when the kernel queue is full (the datagram is
 *         dropped), NETHERNET_STATUS_MESSAGE_TOO_LARGE, NETHERNET_STATUS_UNREACHABLE,
 *         NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_udp_socket_send(nethernet_udp_socket *socket, const nethernet_address *destination,
                                           const void *data, size_t size);

/**
 * @brief Returns the bound address, with the port chosen by the system when zero was requested.
 *
 * @param socket      Open socket.
 * @param out_address Receives the address.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_udp_socket_local_address(const nethernet_udp_socket *socket, nethernet_address *out_address);

/**
 * @brief Closes the socket. The handler is not called after this returns.
 *
 * @param socket Socket to close; null is ignored.
 */
void nethernet_udp_socket_close(nethernet_udp_socket *socket);

#endif /* NETHERNET_PLATFORM_NET_UDP_SOCKET_UDP_SOCKET_H */
