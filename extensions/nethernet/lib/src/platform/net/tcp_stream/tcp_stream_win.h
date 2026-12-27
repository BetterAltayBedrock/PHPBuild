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
 * @file tcp_stream_win.h
 * @brief Windows-only entry point for streams created from accepted sockets.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
