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
 * @file websocket_frame.h
 * @brief WebSocket frames (RFC 6455): writing and an incremental reader that reassembles messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_WEBSOCKET_WEBSOCKET_FRAME_H
#define NETHERNET_WEB_WEBSOCKET_WEBSOCKET_FRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Frame opcode. */
typedef enum nethernet_websocket_opcode {
    NETHERNET_WEBSOCKET_CONTINUATION = 0x0, /**< Continuation of a fragmented message. */
    NETHERNET_WEBSOCKET_TEXT = 0x1,         /**< UTF-8 text. */
    NETHERNET_WEBSOCKET_BINARY = 0x2,       /**< Binary data. */
    NETHERNET_WEBSOCKET_CLOSE = 0x8,        /**< Close, with an optional code and reason. */
    NETHERNET_WEBSOCKET_PING = 0x9,         /**< Ping. */
    NETHERNET_WEBSOCKET_PONG = 0xa,         /**< Pong. */
} nethernet_websocket_opcode;

/** @brief Code of a close frame when the connection ends as intended. */
#define NETHERNET_WEBSOCKET_CLOSE_NORMAL 1000u

/**
 * @brief Writes one unfragmented frame.
 *
 * @param opcode   Opcode.
 * @param payload  Payload; may be null when @p size is zero.
 * @param size     Payload size; at most 125 bytes for control frames.
 * @param mask     Masking key for frames a client sends, or null for an unmasked frame.
 * @param out      Destination; may be null to measure.
 * @param capacity Destination size.
 * @param out_size Receives the frame size, also when the destination is too small.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_websocket_frame_write(nethernet_websocket_opcode opcode, const void *payload, size_t size,
                                                 const uint8_t mask[4], uint8_t *out, size_t capacity,
                                                 size_t *out_size);

/** @brief Receives what a reader decodes. */
typedef struct nethernet_websocket_reader_events {
    /**
     * @brief A complete text or binary message.
     *
     * @param context Value given to nethernet_websocket_reader_init().
     * @param opcode  NETHERNET_WEBSOCKET_TEXT or NETHERNET_WEBSOCKET_BINARY.
     * @param data    Payload, valid during the call.
     * @param size    Payload size.
     */
    void (*on_message)(void *context, nethernet_websocket_opcode opcode, const uint8_t *data, size_t size);

    /**
     * @brief A control frame: close, ping or pong.
     *
     * @param context Value given to nethernet_websocket_reader_init().
     * @param opcode  Opcode.
     * @param data    Payload, valid during the call.
     * @param size    Payload size.
     */
    void (*on_control)(void *context, nethernet_websocket_opcode opcode, const uint8_t *data, size_t size);
} nethernet_websocket_reader_events;

/** @brief Incremental reader; frames may arrive in any split. */
typedef struct nethernet_websocket_reader {
    const nethernet_allocator *allocator;      /**< Provider of the buffers. */
    nethernet_websocket_reader_events events;  /**< Receivers. */
    void *context;                             /**< Argument of the receivers. */
    size_t message_limit;                      /**< Largest message accepted. */
    bool expect_masked;                        /**< Frames must be masked: true on servers. */
    uint8_t *pending;                          /**< Bytes of an incomplete frame. */
    size_t pending_size;                       /**< Bytes held. */
    size_t pending_capacity;                   /**< Buffer size. */
    uint8_t *message;                          /**< Fragments of the message being assembled. */
    size_t message_size;                       /**< Bytes assembled. */
    size_t message_capacity;                   /**< Buffer size. */
    nethernet_websocket_opcode message_opcode; /**< Opcode of the message being assembled. */
    bool in_message;                           /**< A fragmented message is open. */
    bool stopped;                              /**< A receiver asked to stop. */
} nethernet_websocket_reader;

/**
 * @brief Prepares a reader.
 *
 * @param reader        Reader.
 * @param allocator     Provider of the buffers.
 * @param message_limit Largest message accepted.
 * @param expect_masked True when frames must be masked (server side).
 * @param events        Receivers; copied.
 * @param context       Argument of the receivers.
 */
void nethernet_websocket_reader_init(nethernet_websocket_reader *reader, const nethernet_allocator *allocator,
                                     size_t message_limit, bool expect_masked,
                                     const nethernet_websocket_reader_events *events, void *context);

/**
 * @brief Decodes bytes; receivers run inside the call.
 *
 * @param reader Reader.
 * @param data   Received bytes.
 * @param size   Number of bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED for protocol errors, NETHERNET_STATUS_MESSAGE_TOO_LARGE or
 *         NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_websocket_reader_feed(nethernet_websocket_reader *reader, const uint8_t *data, size_t size);

/** @brief Makes the current feed return after the frame being delivered; call from a receiver. */
void nethernet_websocket_reader_stop(nethernet_websocket_reader *reader);

/** @brief Releases the buffers. */
void nethernet_websocket_reader_release(nethernet_websocket_reader *reader);

#endif /* NETHERNET_WEB_WEBSOCKET_WEBSOCKET_FRAME_H */
