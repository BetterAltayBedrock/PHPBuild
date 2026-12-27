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
 * @file tcp_stream_win.h
 * @brief Windows-only entry point for streams created from accepted sockets.
 */

#ifndef NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_WIN_H
#define NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_WIN_H

#include <winsock2.h>

#include "platform/net/socket_address/socket_address.h"
#include "platform/net/tcp_stream/tcp_stream.h"

/**
 * @brief Wraps an accepted overlapped socket in an open stream without callbacks.
 *
 * @param loop       Loop that drives the stream.
 * @param handle     Accepted socket with its accept context updated; owned by the stream on success.
 * @param remote     Peer address.
 * @param out_stream Receives the stream.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_tcp_stream_win_adopt(nethernet_event_loop *loop, SOCKET handle,
                                                const nethernet_socket_address *remote,
                                                nethernet_tcp_stream **out_stream);

#endif /* NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_WIN_H */
