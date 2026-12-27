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
 * @file http_server.h
 * @brief Minimal HTTP/1.1 server over TCP or TLS: one request per connection, answered synchronously or later.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_SERVER_H
#define NETHERNET_WEB_HTTP_HTTP_SERVER_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/runtime/worker_task.h"
#include "security/tls/tls_profile.h"
#include "web/http/http_message.h"

/** @brief Largest response head written by nethernet_http_exchange_respond_with(). */
#define NETHERNET_HTTP_RESPONSE_HEAD_LIMIT 1024u

/** @brief Opaque server. */
typedef struct nethernet_http_server nethernet_http_server;

/** @brief One request waiting for its response. */
typedef struct nethernet_http_exchange nethernet_http_exchange;

/**
 * @brief Receives a complete request; nethernet_http_exchange_respond() must follow exactly once.
 *
 * @param context  Value given to nethernet_http_server_open().
 * @param exchange Exchange to answer.
 * @param request  Request, valid until the response.
 */
typedef void (*nethernet_http_request_handler)(void *context, nethernet_http_exchange *exchange,
                                               const nethernet_http_message *request);

/** @brief Server settings. */
typedef struct nethernet_http_server_config {
    nethernet_address bind_address;   /**< Listening address. */
    const nethernet_tls_profile *tls; /**< Server TLS profile, or null for plain HTTP; must outlive the server. */
    size_t request_limit;             /**< Largest request, head and body. */
    uint32_t request_timeout_ms;      /**< Time to receive a whole request. */
    size_t connection_limit;          /**< Most connections open at once. */
    size_t connections_per_address;   /**< Most of them from one IPv4 address or IPv6 /64 prefix, requests that wait for
                                           their answer included; zero for no limit. */
} nethernet_http_server_config;

/**
 * @brief Starts listening on a worker. Worker thread only.
 *
 * @param worker     Worker that owns the server.
 * @param allocator  Provider; must outlive the server.
 * @param config     Settings; copied.
 * @param handler    Request consumer.
 * @param context    Argument of @p handler.
 * @param out_server Receives the server, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_ADDRESS_IN_USE,
 *         NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_http_server_open(nethernet_worker *worker, const nethernet_allocator *allocator,
                                            const nethernet_http_server_config *config,
                                            nethernet_http_request_handler handler, void *context,
                                            nethernet_http_server **out_server);

/** @brief Returns the bound address with its actual port. */
nethernet_address nethernet_http_server_local_address(const nethernet_http_server *server);

/**
 * @brief Stops accepting and drops connections still reading; pending exchanges keep working until answered.
 *
 * @param server Server; null is ignored.
 */
void nethernet_http_server_close(nethernet_http_server *server);

/**
 * @brief Sends the response and closes the connection; the exchange is gone afterwards.
 *
 * @param exchange     Exchange.
 * @param status       Status code.
 * @param content_type Content type, or null.
 * @param body         Body bytes; may be null when @p body_size is zero.
 * @param body_size    Body size.
 */
void nethernet_http_exchange_respond(nethernet_http_exchange *exchange, uint16_t status, const char *content_type,
                                     const void *body, size_t body_size);

/**
 * @brief Sends the response with further header lines and closes the connection; the exchange is gone afterwards.
 *
 * A head longer than NETHERNET_HTTP_RESPONSE_HEAD_LIMIT sends nothing and closes the connection.
 *
 * @param exchange     Exchange.
 * @param status       Status code.
 * @param content_type Content type, or null.
 * @param headers      Header lines, each ending with CRLF, or null.
 * @param body         Body bytes; may be null when @p body_size is zero.
 * @param body_size    Body size.
 */
void nethernet_http_exchange_respond_with(nethernet_http_exchange *exchange, uint16_t status, const char *content_type,
                                          const char *headers, const void *body, size_t body_size);

/** @brief Returns the client address of an exchange. */
nethernet_address nethernet_http_exchange_remote_address(const nethernet_http_exchange *exchange);

#endif /* NETHERNET_WEB_HTTP_HTTP_SERVER_H */
