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
 * @file http_reader.h
 * @brief Incremental reader of one HTTP/1.1 request or response with Content-Length, chunked or close-delimited bodies.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_READER_H
#define NETHERNET_WEB_HTTP_HTTP_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "web/http/http_message.h"

/** @brief Kind of message expected. */
typedef enum nethernet_http_reader_kind {
    NETHERNET_HTTP_READ_REQUEST = 0, /**< Server side. */
    NETHERNET_HTTP_READ_RESPONSE,    /**< Client side. */
} nethernet_http_reader_kind;

/** @brief How the body of the message being read is delimited. */
typedef enum nethernet_http_reader_framing {
    NETHERNET_HTTP_FRAMING_UNKNOWN = 0, /**< The head is not complete yet. */
    NETHERNET_HTTP_FRAMING_LENGTH,      /**< Content-Length. */
    NETHERNET_HTTP_FRAMING_CHUNKED,     /**< Chunks are being decoded. */
    NETHERNET_HTTP_FRAMING_TRAILERS,    /**< The last chunk arrived; trailer lines follow. */
} nethernet_http_reader_framing;

/** @brief Progress of a reader between calls. */
typedef struct nethernet_http_reader_progress {
    size_t head_scanned;                   /**< Bytes already searched for the end of the head. */
    size_t head_size;                      /**< Size of the head with its blank line; zero until it is complete. */
    nethernet_http_reader_framing framing; /**< Delimitation of the body. */
    uint64_t content_length;               /**< Body size announced by Content-Length. */
    size_t position;                       /**< Chunked: next byte to decode. */
    size_t decoded;                        /**< Chunked: body bytes decoded so far. */
} nethernet_http_reader_progress;

/** @brief Reader state. */
typedef struct nethernet_http_reader {
    const nethernet_allocator *allocator;    /**< Provider of the buffers. */
    nethernet_http_reader_kind kind;         /**< Expected message. */
    size_t limit;                            /**< Largest message, head and body together. */
    uint8_t *buffer;                         /**< Received bytes; decoded chunks are moved together after the head. */
    size_t capacity;                         /**< Buffer size. */
    size_t size;                             /**< Bytes received. */

    bool complete;                           /**< A whole message was read. */
    bool until_close;                        /**< The response body ends with the connection. */
    nethernet_http_reader_progress progress; /**< Where reading stands, so each byte is examined once. */
    nethernet_http_message message;          /**< The message once complete. */
} nethernet_http_reader;

/**
 * @brief Prepares an empty reader.
 *
 * @param reader    Reader.
 * @param allocator Provider; must outlive the reader.
 * @param kind      Expected message.
 * @param limit     Largest message accepted.
 */
void nethernet_http_reader_init(nethernet_http_reader *reader, const nethernet_allocator *allocator,
                                nethernet_http_reader_kind kind, size_t limit);

/** @brief Frees the buffers. */
void nethernet_http_reader_release(nethernet_http_reader *reader);

/**
 * @brief Adds received bytes and parses as far as possible.
 *
 * @param reader Reader.
 * @param data   Bytes.
 * @param size   Number of bytes.
 * @return NETHERNET_STATUS_OK, also while incomplete (see nethernet_http_reader_message()); NETHERNET_STATUS_MALFORMED;
 *         NETHERNET_STATUS_MESSAGE_TOO_LARGE; NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_http_reader_feed(nethernet_http_reader *reader, const uint8_t *data, size_t size);

/**
 * @brief Completes a response whose body ends with the connection.
 *
 * @param reader Reader that received a response head without length.
 * @return NETHERNET_STATUS_OK when a message is now complete, NETHERNET_STATUS_MALFORMED otherwise.
 */
nethernet_status nethernet_http_reader_finish(nethernet_http_reader *reader);

/** @brief Returns the message once complete, or null. */
const nethernet_http_message *nethernet_http_reader_message(const nethernet_http_reader *reader);

#endif /* NETHERNET_WEB_HTTP_HTTP_READER_H */
