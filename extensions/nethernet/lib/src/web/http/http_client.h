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
 * @file http_client.h
 * @brief One HTTP/1.1 request over a new TCP or TLS connection, with a deadline.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_CLIENT_H
#define NETHERNET_WEB_HTTP_HTTP_CLIENT_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/runtime/worker_task.h"
#include "security/tls/tls_profile.h"
#include "web/http/http_message.h"

/** @brief Opaque request in progress. */
typedef struct nethernet_http_request nethernet_http_request;

/**
 * @brief Receives the outcome; the request is gone when it returns.
 *
 * @param context  Value given to nethernet_http_request_start().
 * @param status   NETHERNET_STATUS_OK with a response, or the failure: NETHERNET_STATUS_TIMED_OUT,
 *                 NETHERNET_STATUS_HANDSHAKE_FAILED, NETHERNET_STATUS_CONNECTION_REFUSED, NETHERNET_STATUS_MALFORMED,
 *                 ...
 * @param response Response when @p status is NETHERNET_STATUS_OK, null otherwise.
 */
typedef void (*nethernet_http_response_handler)(void *context, nethernet_status status,
                                                const nethernet_http_message *response);

/** @brief Request description. */
typedef struct nethernet_http_request_setup {
    nethernet_address remote;         /**< Server address. */
    const char *host;                 /**< Host header; without its port, the TLS server name. */
    const nethernet_tls_profile *tls; /**< Client TLS profile, or null for plain HTTP. */
    const char *method;               /**< Method. */
    const char *target;               /**< Request target. */
    const char *content_type;         /**< Content type of the body, or null without body. */
    const void *body;                 /**< Body bytes; copied. */
    size_t body_size;                 /**< Body size. */
    size_t response_limit;            /**< Largest response accepted. */
    uint32_t timeout_ms;              /**< Deadline for the whole exchange. */
    const char *headers;              /**< Further header lines, each ending with CRLF, or null. */
} nethernet_http_request_setup;

/**
 * @brief Connects and sends a request. Worker thread only.
 *
 * @param worker      Worker running the request.
 * @param allocator   Provider; must outlive the request.
 * @param setup       Request description; copied.
 * @param handler     Outcome consumer, called once unless the request is cancelled.
 * @param context     Argument of @p handler.
 * @param out_request Receives the request, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or the statuses of
 *         nethernet_tcp_stream_connect().
 */
nethernet_status nethernet_http_request_start(nethernet_worker *worker, const nethernet_allocator *allocator,
                                              const nethernet_http_request_setup *setup,
                                              nethernet_http_response_handler handler, void *context,
                                              nethernet_http_request **out_request);

/** @brief Abandons a request; its handler is not called. */
void nethernet_http_request_cancel(nethernet_http_request *request);

#endif /* NETHERNET_WEB_HTTP_HTTP_CLIENT_H */
