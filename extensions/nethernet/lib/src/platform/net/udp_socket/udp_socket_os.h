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
 * @file udp_socket_os.h
 * @brief UDP socket record, the functions each platform variant provides and the hooks they call back.
 */

#ifndef NETHERNET_PLATFORM_NET_UDP_SOCKET_UDP_SOCKET_OS_H
#define NETHERNET_PLATFORM_NET_UDP_SOCKET_UDP_SOCKET_OS_H

#include "platform/net/socket_address/socket_address.h"
#include "platform/net/udp_socket/udp_socket.h"

/** @brief Platform state of a socket, defined by the variant. */
typedef struct nethernet_udp_socket_os nethernet_udp_socket_os;

/** @brief Socket record shared by udp_socket.c and its platform variant. */
struct nethernet_udp_socket {
    nethernet_event_loop *loop;                 /**< Loop that delivers the datagrams. */
    nethernet_udp_receive_handler handler;      /**< Datagram receiver. */
    void *context;                              /**< Argument of @ref handler. */
    nethernet_address_family family;            /**< Family of the platform socket. */
    bool closed;                                /**< Set by nethernet_udp_socket_close(). */
    nethernet_event_loop_retirement retirement; /**< Deferred release record. */
    nethernet_udp_socket_os *os;                /**< Platform state. */
};

/** @brief Creates, configures and binds the platform socket and starts receiving. */
nethernet_status nethernet_udp_socket_os_open(nethernet_udp_socket *udp, const nethernet_socket_address *bind_address,
                                              const nethernet_udp_socket_options *options);

/** @brief Sends one datagram. */
nethernet_status nethernet_udp_socket_os_send(nethernet_udp_socket *udp, const nethernet_socket_address *destination,
                                              const void *data, size_t size);

/** @brief Reads the bound address. */
nethernet_status nethernet_udp_socket_os_local_address(const nethernet_udp_socket *udp,
                                                       nethernet_socket_address *out_address);

/** @brief Closes the platform socket and calls nethernet_udp_socket_retire() once nothing refers to it. */
void nethernet_udp_socket_os_close(nethernet_udp_socket *udp);

/** @brief Frees the platform state. */
void nethernet_udp_socket_os_free(nethernet_udp_socket *udp);

/** @brief Passes a received datagram to the handler unless the socket is closed. */
void nethernet_udp_socket_deliver(nethernet_udp_socket *socket, const nethernet_socket_address *source,
                                  const uint8_t *data, size_t size);

/** @brief Schedules the release of a closed socket after the current dispatch round. */
void nethernet_udp_socket_retire(nethernet_udp_socket *socket);

#endif /* NETHERNET_PLATFORM_NET_UDP_SOCKET_UDP_SOCKET_OS_H */
