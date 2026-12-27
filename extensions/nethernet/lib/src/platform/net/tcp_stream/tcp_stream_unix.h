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
 * @file tcp_stream_unix.h
 * @brief Linux-only entry point for streams created from accepted descriptors.
 */

#ifndef NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_UNIX_H
#define NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_UNIX_H

#include "platform/net/socket_address/socket_address.h"
#include "platform/net/tcp_stream/tcp_stream.h"

/**
 * @brief Wraps an accepted, non-blocking descriptor in an open stream without callbacks.
 *
 * @param loop       Loop that drives the stream.
 * @param fd         Accepted descriptor; owned by the stream on success.
 * @param remote     Peer address.
 * @param out_stream Receives the stream.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_tcp_stream_unix_adopt(nethernet_event_loop *loop, int fd,
                                                 const nethernet_socket_address *remote,
                                                 nethernet_tcp_stream **out_stream);

#endif /* NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_UNIX_H */
