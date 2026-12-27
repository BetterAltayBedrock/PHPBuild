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
 * @file http_message.h
 * @brief Parsed HTTP/1.1 request or response whose texts point into the reader's buffer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_MESSAGE_H
#define NETHERNET_WEB_HTTP_HTTP_MESSAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/encoding/text_view.h"

#define NETHERNET_HTTP_HEADER_LIMIT 48u /**< Headers kept per message. */

/** @brief Status codes the library sends or tells apart. */
typedef enum nethernet_http_status {
    NETHERNET_HTTP_SWITCHING_PROTOCOLS = 101,
    NETHERNET_HTTP_OK = 200,
    NETHERNET_HTTP_NO_CONTENT = 204,
    NETHERNET_HTTP_NOT_MODIFIED = 304,
    NETHERNET_HTTP_BAD_REQUEST = 400,
    NETHERNET_HTTP_FORBIDDEN = 403,
    NETHERNET_HTTP_NOT_FOUND = 404,
    NETHERNET_HTTP_METHOD_NOT_ALLOWED = 405,
    NETHERNET_HTTP_REQUEST_TIMEOUT = 408,
    NETHERNET_HTTP_CONTENT_TOO_LARGE = 413,
    NETHERNET_HTTP_UNSUPPORTED_MEDIA_TYPE = 415,
    NETHERNET_HTTP_TOO_MANY_REQUESTS = 429,
    NETHERNET_HTTP_INTERNAL_SERVER_ERROR = 500,
    NETHERNET_HTTP_SERVICE_UNAVAILABLE = 503,
} nethernet_http_status;

/** @brief One header field. */
typedef struct nethernet_http_header {
    nethernet_text_view name;  /**< Field name. */
    nethernet_text_view value; /**< Field value without surrounding spaces. */
} nethernet_http_header;

/** @brief Message. */
typedef struct nethernet_http_message {
    nethernet_text_view method;                                 /**< Request method; empty for responses. */
    nethernet_text_view target;                                 /**< Request target; empty for responses. */
    uint16_t status;                                            /**< Response status; zero for requests. */
    uint8_t minor_version;                                      /**< 0 for HTTP/1.0, 1 for HTTP/1.1. */
    size_t header_count;                                        /**< Entries used in @c headers. */
    nethernet_http_header headers[NETHERNET_HTTP_HEADER_LIMIT]; /**< Header fields in order. */
    const uint8_t *body;                                        /**< Body after transfer decoding. */
    size_t body_size;                                           /**< Body size. */
} nethernet_http_message;

/**
 * @brief Finds a header field by name, ignoring case.
 *
 * @param message Message.
 * @param name    Field name.
 * @return Value, or a view with null data when absent.
 */
nethernet_text_view nethernet_http_message_header(const nethernet_http_message *message, const char *name);

/** @brief Returns true when a text can be the value of a header field: no control character except the tab. */
bool nethernet_http_is_field_value(nethernet_text_view value);

/** @brief Returns true for the codes 200 to 299. */
bool nethernet_http_status_is_success(uint16_t status);

/** @brief Returns true when @p view equals @p text ignoring ASCII case. */
bool nethernet_http_text_equal_ignoring_case(nethernet_text_view view, const char *text);

#endif /* NETHERNET_WEB_HTTP_HTTP_MESSAGE_H */
