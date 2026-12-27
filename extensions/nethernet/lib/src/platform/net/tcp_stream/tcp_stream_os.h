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
 * @file tcp_stream_os.h
 * @brief TCP stream record, the functions each platform variant provides and the hooks they call back.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_OS_H
#define NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_OS_H

#include <stdbool.h>

#include "core/memory/byte_queue.h"
#include "platform/net/socket_address/socket_address.h"
#include "platform/net/tcp_stream/tcp_stream.h"

/** @brief Platform state of a stream, defined by the variant. */
typedef struct nethernet_tcp_stream_os nethernet_tcp_stream_os;

/** @brief Life cycle of a stream. */
typedef enum nethernet_tcp_stream_state {
    NETHERNET_TCP_STREAM_CONNECTING, /**< Outgoing connection in progress. */
    NETHERNET_TCP_STREAM_OPEN,       /**< Connected; callbacks are delivered. */
    NETHERNET_TCP_STREAM_FLUSHING,   /**< Closing after the queue drains; no callbacks. */
    NETHERNET_TCP_STREAM_CLOSED,     /**< Closed; waiting for release. */
} nethernet_tcp_stream_state;

/** @brief Stream record shared by tcp_stream.c and its platform variant. */
struct nethernet_tcp_stream {
    nethernet_event_loop *loop;                 /**< Loop that drives the stream. */
    nethernet_tcp_stream_events events;         /**< Callbacks. */
    void *context;                              /**< Argument of the callbacks. */
    bool attached;                              /**< True once callbacks are set. */
    nethernet_address remote;                   /**< Peer address. */
    nethernet_byte_queue send_queue;            /**< Bytes waiting to be sent. */
    nethernet_tcp_stream_state state;           /**< Life cycle state. */
    nethernet_event_loop_retirement retirement; /**< Deferred release record. */
    nethernet_tcp_stream_os *os;                /**< Platform state. */
};

/**
 * @brief Allocates a stream record without platform state.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_tcp_stream_create_record(nethernet_event_loop *loop, nethernet_tcp_stream_state state,
                                                    const nethernet_address *remote, nethernet_tcp_stream **out_stream);

/** @brief Frees a record whose platform state was never created. */
void nethernet_tcp_stream_discard_record(nethernet_tcp_stream *stream);

/** @brief Opens the platform socket and starts connecting to @p remote. */
nethernet_status nethernet_tcp_stream_os_connect(nethernet_tcp_stream *stream, const nethernet_socket_address *remote);

/**
 * @brief Begins reading an accepted stream.
 *
 * Called once, after the accept handler attached its callbacks, so that a connection that is already gone is reported
 * through on_closed like any other.
 */
void nethernet_tcp_stream_os_start(nethernet_tcp_stream *stream);

/** @brief Starts sending queued bytes if the connection allows it. */
void nethernet_tcp_stream_os_flush(nethernet_tcp_stream *stream);

/**
 * @brief Closes the platform socket and calls nethernet_tcp_stream_retire() once nothing refers to it.
 *
 * @param stream   Stream.
 * @param graceful True to signal the end of the data to the peer before closing.
 */
void nethernet_tcp_stream_os_close(nethernet_tcp_stream *stream, bool graceful);

/** @brief Frees the platform state. */
void nethernet_tcp_stream_os_free(nethernet_tcp_stream *stream);

/** @brief Records a completed outgoing connection and notifies the owner. */
void nethernet_tcp_stream_handle_connected(nethernet_tcp_stream *stream);

/** @brief Delivers received bytes to the owner. */
void nethernet_tcp_stream_handle_data(nethernet_tcp_stream *stream, const uint8_t *data, size_t size);

/** @brief Ends the stream because of a failure or of the peer closing, and notifies the owner. */
void nethernet_tcp_stream_handle_failure(nethernet_tcp_stream *stream, nethernet_status reason);

/** @brief Called by the variant when the send queue becomes empty. */
void nethernet_tcp_stream_handle_drained(nethernet_tcp_stream *stream);

/** @brief Schedules the release of a closed stream after the current dispatch round. */
void nethernet_tcp_stream_retire(nethernet_tcp_stream *stream);

#endif /* NETHERNET_PLATFORM_NET_TCP_STREAM_TCP_STREAM_OS_H */
