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
 * @file http_writer.h
 * @brief Formats HTTP/1.1 request and response heads.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_WRITER_H
#define NETHERNET_WEB_HTTP_HTTP_WRITER_H

#include <stddef.h>
#include <stdint.h>

#include "core/encoding/text_builder.h"

/**
 * @brief Writes a request head that closes the connection after the response.
 *
 * @param builder      Destination.
 * @param method       Method, such as "GET".
 * @param host         Value of the Host header.
 * @param target       Request target, such as "/v1/join".
 * @param content_type Content type of the body, or null without body.
 * @param body_size    Body size written as Content-Length when a content type is given.
 * @param headers      Further header lines, each ending with CRLF, or null.
 */
void nethernet_http_write_request_head(nethernet_text_builder *builder, const char *method, const char *host,
                                       const char *target, const char *content_type, size_t body_size,
                                       const char *headers);

/**
 * @brief Writes a response head that closes the connection after the body.
 *
 * @param builder      Destination.
 * @param status       Status code.
 * @param content_type Content type of the body, or null.
 * @param body_size    Body size written as Content-Length.
 * @param headers      Further header lines, each ending with CRLF, or null.
 */
void nethernet_http_write_response_head(nethernet_text_builder *builder, uint16_t status, const char *content_type,
                                        size_t body_size, const char *headers);

/** @brief Returns the standard reason phrase of a status code, or "Unknown". */
const char *nethernet_http_reason_phrase(uint16_t status);

#endif /* NETHERNET_WEB_HTTP_HTTP_WRITER_H */
