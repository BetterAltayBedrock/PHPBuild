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
 * @file http_writer.c
 * @brief Formats HTTP/1.1 request and response heads.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_writer.h"

#include "web/http/http_message.h"
#include "web/http/http_names.h"

/* Fixed text of the heads this module writes. */
#define WRITER_CONTENT_TYPE   NETHERNET_HTTP_HEADER_CONTENT_TYPE ": "
#define WRITER_CONTENT_LENGTH NETHERNET_HTTP_HEADER_CONTENT_LENGTH ": "
#define WRITER_REQUEST_FIELDS                                                                                          \
    "\r\nUser-Agent: " NETHERNET_HTTP_AGENT "\r\nAccept: */*\r\nConnection: close\r\n"
#define WRITER_RESPONSE_FIELDS                                                                                         \
    "\r\nServer: " NETHERNET_HTTP_AGENT "\r\nConnection: close\r\nCache-Control: no-store\r\n"

void nethernet_http_write_request_head(nethernet_text_builder *builder, const char *method, const char *host,
                                       const char *target, const char *content_type, const size_t body_size,
                                       const char *headers)
{
    nethernet_text_builder_append_string(builder, method);
    nethernet_text_builder_append_string(builder, " ");
    nethernet_text_builder_append_string(builder, target);
    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_REQUEST_LINE_END);
    nethernet_text_builder_append_string(builder, host);
    nethernet_text_builder_append_string(builder, WRITER_REQUEST_FIELDS);

    if (content_type != NULL) {
        nethernet_text_builder_append_string(builder, WRITER_CONTENT_TYPE);
        nethernet_text_builder_append_string(builder, content_type);
        nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END WRITER_CONTENT_LENGTH);
        nethernet_text_builder_append_decimal(builder, body_size);
        nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);
    }

    if (headers != NULL) {
        nethernet_text_builder_append_string(builder, headers);
    }

    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);
}

void nethernet_http_write_response_head(nethernet_text_builder *builder, const uint16_t status,
                                        const char *content_type, const size_t body_size, const char *headers)
{
    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_VERSION " ");
    nethernet_text_builder_append_decimal(builder, status);
    nethernet_text_builder_append_string(builder, " ");
    nethernet_text_builder_append_string(builder, nethernet_http_reason_phrase(status));
    nethernet_text_builder_append_string(builder, WRITER_RESPONSE_FIELDS);

    if (content_type != NULL) {
        nethernet_text_builder_append_string(builder, WRITER_CONTENT_TYPE);
        nethernet_text_builder_append_string(builder, content_type);
        nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);
    }

    nethernet_text_builder_append_string(builder, WRITER_CONTENT_LENGTH);
    nethernet_text_builder_append_decimal(builder, body_size);
    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);

    if (headers != NULL) {
        nethernet_text_builder_append_string(builder, headers);
    }

    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);
}

const char *nethernet_http_reason_phrase(const uint16_t status)
{
    switch (status) {
    case NETHERNET_HTTP_OK:
        return "OK";
    case NETHERNET_HTTP_BAD_REQUEST:
        return "Bad Request";
    case NETHERNET_HTTP_FORBIDDEN:
        return "Forbidden";
    case NETHERNET_HTTP_NOT_FOUND:
        return "Not Found";
    case NETHERNET_HTTP_METHOD_NOT_ALLOWED:
        return "Method Not Allowed";
    case NETHERNET_HTTP_REQUEST_TIMEOUT:
        return "Request Timeout";
    case NETHERNET_HTTP_CONTENT_TOO_LARGE:
        return "Content Too Large";
    case NETHERNET_HTTP_UNSUPPORTED_MEDIA_TYPE:
        return "Unsupported Media Type";
    case NETHERNET_HTTP_TOO_MANY_REQUESTS:
        return "Too Many Requests";
    case NETHERNET_HTTP_INTERNAL_SERVER_ERROR:
        return "Internal Server Error";
    case NETHERNET_HTTP_SERVICE_UNAVAILABLE:
        return "Service Unavailable";
    default:
        return "Unknown";
    }
}
