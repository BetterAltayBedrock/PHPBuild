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
 * @file tls_stream.h
 * @brief TLS over a TCP stream with the TCP stream's callbacks: on_connected once the handshake ends.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_TLS_TLS_STREAM_H
#define NETHERNET_SECURITY_TLS_TLS_STREAM_H

#include <stddef.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/net/byte_stream/byte_stream.h"
#include "platform/net/event_loop/event_loop.h"
#include "platform/net/tcp_stream/tcp_stream.h"
#include "security/tls/tls_profile.h"

/** @brief Opaque stream. */
typedef struct nethernet_tls_stream nethernet_tls_stream;

/**
 * @brief Starts the server side over an accepted connection; call it from the accept handler.
 *
 * @param allocator  Provider; must outlive the stream.
 * @param profile    Server profile; the stream holds it until it is released.
 * @param tcp        Accepted connection; the TLS stream takes it over.
 * @param events     Callbacks; on_connected runs when the handshake completes.
 * @param context    Argument of the callbacks.
 * @param out_stream Receives the stream, or null on failure, in which case @p tcp is closed.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_tls_stream_accept(const nethernet_allocator *allocator, const nethernet_tls_profile *profile,
                                             nethernet_tcp_stream *tcp, const nethernet_tcp_stream_events *events,
                                             void *context, nethernet_tls_stream **out_stream);

/** @brief Server a client stream connects to and how it is verified. */
typedef struct nethernet_tls_server {
    const nethernet_tls_profile *profile; /**< Client profile; the stream holds it until it is released. */
    const nethernet_address *remote;      /**< Server address. */
    const char *name;                     /**< Host name sent as SNI and matched against the certificate. */
} nethernet_tls_server;

/**
 * @brief Connects to a server and runs the client handshake, verifying the certificate for the server name.
 *
 * @param allocator  Provider; must outlive the stream.
 * @param loop       Event loop of the calling worker.
 * @param server     Server to connect to; read during the call.
 * @param events     Callbacks.
 * @param context    Argument of the callbacks.
 * @param out_stream Receives the stream, or null on failure.
 * @return NETHERNET_STATUS_OK or the statuses of nethernet_tcp_stream_connect(); a connection that never opens reports
 * the
 *         reason of the TCP stream through on_closed, and handshake failures NETHERNET_STATUS_HANDSHAKE_FAILED.
 */
nethernet_status nethernet_tls_stream_connect(const nethernet_allocator *allocator, nethernet_event_loop *loop,
                                              const nethernet_tls_server *server,
                                              const nethernet_tcp_stream_events *events, void *context,
                                              nethernet_tls_stream **out_stream);

/** @brief Encrypts and queues bytes entirely or not at all. */
nethernet_status nethernet_tls_stream_write(nethernet_tls_stream *stream, const void *data, size_t size);

/** @brief Sends close_notify, flushes and closes; no callback follows. */
void nethernet_tls_stream_close(nethernet_tls_stream *stream);

/** @brief Returns the byte stream handle of the TLS stream. */
nethernet_byte_stream nethernet_byte_stream_for_tls(nethernet_tls_stream *stream);

#endif /* NETHERNET_SECURITY_TLS_TLS_STREAM_H */
