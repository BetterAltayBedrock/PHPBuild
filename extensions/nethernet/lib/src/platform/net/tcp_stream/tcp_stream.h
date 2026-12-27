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
 * @file tcp_stream.h
 * @brief Non-blocking TCP connection with a bounded send queue, driven by an event loop.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_H
#define NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"
#include "platform/net/event_loop/event_loop.h"

/** @brief TCP connection owned by one event loop. */
typedef struct nethernet_tcp_stream nethernet_tcp_stream;

/** @brief Default limit of the send queue, in bytes. */
#define NETHERNET_TCP_STREAM_QUEUE_LIMIT ((size_t)4 * 1024 * 1024)

/**
 * @brief Callbacks of a stream. Every callback may close the stream.
 *
 * No callback runs after nethernet_tcp_stream_close() or nethernet_tcp_stream_close_after_flush().
 */
typedef struct nethernet_tcp_stream_events {
    /**
     * @brief The outgoing connection was established. Not used for accepted streams.
     *
     * @param context Value given with the callbacks.
     */
    void (*on_connected)(void *context);

    /**
     * @brief Bytes arrived.
     *
     * @param context Value given with the callbacks.
     * @param data    Received bytes, valid during the call.
     * @param size    Number of bytes; never zero.
     */
    void (*on_data)(void *context, const uint8_t *data, size_t size);

    /**
     * @brief The connection ended: NETHERNET_STATUS_CLOSED when the peer closed it, otherwise the failure.
     *
     * Final callback; the stream is released when it returns.
     *
     * @param context Value given with the callbacks.
     * @param reason  Why the connection ended.
     */
    void (*on_closed)(void *context, nethernet_status reason);
} nethernet_tcp_stream_events;

/**
 * @brief Starts an outgoing connection. The outcome arrives as on_connected or on_closed.
 *
 * @param loop       Loop that drives the stream.
 * @param remote     Peer address.
 * @param events     Callbacks; copied.
 * @param context    Argument of the callbacks.
 * @param out_stream Receives the stream, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_SYSTEM_FAILURE. Connection failures are reported through on_closed.
 */
nethernet_status nethernet_tcp_stream_connect(nethernet_event_loop *loop, const nethernet_address *remote,
                                              const nethernet_tcp_stream_events *events, void *context,
                                              nethernet_tcp_stream **out_stream);

/**
 * @brief Sets the callbacks of an accepted stream.
 *
 * Must be called from the accept handler; a stream left without callbacks is closed when the
 * handler returns.
 *
 * @param stream  Accepted stream.
 * @param events  Callbacks; copied.
 * @param context Argument of the callbacks.
 */
void nethernet_tcp_stream_attach(nethernet_tcp_stream *stream, const nethernet_tcp_stream_events *events,
                                 void *context);

/**
 * @brief Queues a copy of bytes for sending, entirely or not at all.
 *
 * @param stream Stream that is connecting or open.
 * @param data   Bytes; may be null when @p size is zero.
 * @param size   Number of bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_WOULD_BLOCK when the queue limit would be exceeded,
 *         NETHERNET_STATUS_CLOSED, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_tcp_stream_write(nethernet_tcp_stream *stream, const void *data, size_t size);

/**
 * @brief Changes the send queue limit.
 *
 * @param stream Stream.
 * @param limit  Most queued bytes; zero for no limit.
 */
void nethernet_tcp_stream_set_queue_limit(nethernet_tcp_stream *stream, size_t limit);

/** @brief Returns the peer address. */
nethernet_address nethernet_tcp_stream_remote_address(const nethernet_tcp_stream *stream);

/**
 * @brief Closes the connection at once, discarding queued bytes.
 *
 * @param stream Stream to close; null is ignored.
 */
void nethernet_tcp_stream_close(nethernet_tcp_stream *stream);

/**
 * @brief Sends the queued bytes, then closes the connection.
 *
 * @param stream Stream to close; null is ignored.
 */
void nethernet_tcp_stream_close_after_flush(nethernet_tcp_stream *stream);

#endif /* NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_H */
