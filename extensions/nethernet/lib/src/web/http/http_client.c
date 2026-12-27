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
 * @file http_client.c
 * @brief One HTTP/1.1 request over a new TCP or TLS connection.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_client.h"

#include <string.h>

#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/text_builder.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/net/byte_stream/byte_stream.h"
#include "platform/runtime/worker.h"
#include "security/tls/tls_stream.h"
#include "web/http/http_reader.h"
#include "web/http/http_writer.h"

struct nethernet_http_request {
    const nethernet_allocator *allocator;
    nethernet_worker *worker;
    nethernet_http_response_handler handler;
    void *context;
    nethernet_byte_stream stream;
    bool stream_open;
    nethernet_timer timer;
    nethernet_worker_operation operation;
    nethernet_http_reader reader;
    uint8_t *outgoing;
    size_t outgoing_size;
};

static void request_free(nethernet_http_request *request)
{
    nethernet_worker_untrack(request->worker, &request->operation);
    nethernet_timer_wheel_cancel(nethernet_worker_timers(request->worker), &request->timer);
    nethernet_http_reader_release(&request->reader);

    if (request->outgoing != NULL) {
        nethernet_release(request->allocator, request->outgoing, request->outgoing_size);
    }

    nethernet_release(request->allocator, request, sizeof(*request));
}

static void request_close_stream(nethernet_http_request *request)
{
    if (request->stream_open) {
        request->stream_open = false;
        nethernet_byte_stream_close(request->stream);
    }
}

static void request_complete(nethernet_http_request *request, const nethernet_status status,
                             const nethernet_http_message *response)
{
    request_close_stream(request);
    request->handler(request->context, status, response);
    request_free(request);
}

static void request_on_connected(void *context)
{
    nethernet_http_request *request = context;

    if (nethernet_byte_stream_write(request->stream, request->outgoing, request->outgoing_size) !=
        NETHERNET_STATUS_OK) {
        request_complete(request, NETHERNET_STATUS_CONNECTION_RESET, NULL);
    }
}

static void request_on_data(void *context, const uint8_t *data, const size_t size)
{
    nethernet_http_request *request = context;
    const nethernet_status status = nethernet_http_reader_feed(&request->reader, data, size);
    const nethernet_http_message *response = nethernet_http_reader_message(&request->reader);

    if (status != NETHERNET_STATUS_OK) {
        request_complete(request, status, NULL);
    } else if (response != NULL) {
        request_complete(request, NETHERNET_STATUS_OK, response);
    }
}

static void request_on_closed(void *context, const nethernet_status reason)
{
    nethernet_http_request *request = context;
    request->stream_open = false;

    if (nethernet_http_reader_finish(&request->reader) == NETHERNET_STATUS_OK) {
        request_complete(request, NETHERNET_STATUS_OK, nethernet_http_reader_message(&request->reader));
    } else {
        request_complete(request, reason == NETHERNET_STATUS_CLOSED ? NETHERNET_STATUS_CONNECTION_RESET : reason, NULL);
    }
}

static const nethernet_tcp_stream_events request_events = {
    .on_connected = request_on_connected,
    .on_data = request_on_data,
    .on_closed = request_on_closed,
};

static void request_timed_out(nethernet_timer *timer, void *context)
{
    (void)timer;
    request_complete(context, NETHERNET_STATUS_TIMED_OUT, NULL);
}

static void request_abort(nethernet_worker_operation *operation)
{
    request_complete(NETHERNET_CONTAINER_OF(operation, nethernet_http_request, operation), NETHERNET_STATUS_CLOSED,
                     NULL);
}

static nethernet_status request_compose(nethernet_http_request *request, const nethernet_http_request_setup *setup)
{
    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, NULL, 0);
    nethernet_http_write_request_head(&builder, setup->method, setup->host, setup->target, setup->content_type,
                                      setup->body_size, setup->headers);
    const size_t head_size = builder.size;
    request->outgoing_size = head_size + setup->body_size;
    request->outgoing = nethernet_allocate(request->allocator, request->outgoing_size, 1);

    if (request->outgoing == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_text_builder_init(&builder, (char *)request->outgoing, head_size);
    nethernet_http_write_request_head(&builder, setup->method, setup->host, setup->target, setup->content_type,
                                      setup->body_size, setup->headers);

    if (setup->body_size > 0) {
        memcpy(request->outgoing + head_size, setup->body, setup->body_size);
    }

    return NETHERNET_STATUS_OK;
}

/* The TLS server name is the Host header without port or IPv6 brackets. */
static bool request_server_name(const char *host, char *out, const size_t capacity)
{
    const char *start = host[0] == '[' ? host + 1 : host;
    const char *end = host[0] == '[' ? strchr(start, ']') : strchr(start, ':');
    const size_t size = end != NULL ? (size_t)(end - start) : nethernet_bounded_length(start, NETHERNET_TEXT_LIMIT);

    if (size == 0 || size >= capacity) {
        return false;
    }

    memcpy(out, start, size);
    out[size] = '\0';

    return true;
}

nethernet_status nethernet_http_request_start(nethernet_worker *worker, const nethernet_allocator *allocator,
                                              const nethernet_http_request_setup *setup,
                                              const nethernet_http_response_handler handler, void *context,
                                              nethernet_http_request **out_request)
{
    *out_request = NULL;

    if (setup == NULL || handler == NULL || setup->host == NULL || setup->method == NULL || setup->target == NULL ||
        (setup->body == NULL && setup->body_size > 0) || setup->response_limit == 0 ||
        (setup->tls != NULL && nethernet_tls_profile_is_server(setup->tls))) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_http_request *request = nethernet_allocate_zeroed(allocator, sizeof(*request),
                                                                _Alignof(nethernet_http_request));

    if (request == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    request->allocator = allocator;
    request->worker = worker;
    request->handler = handler;
    request->context = context;
    nethernet_http_reader_init(&request->reader, allocator, NETHERNET_HTTP_READ_RESPONSE, setup->response_limit);
    nethernet_timer_init(&request->timer, request_timed_out, request);
    nethernet_status status = request_compose(request, setup);

    char server_name[256];

    if (status == NETHERNET_STATUS_OK && setup->tls != NULL) {
        nethernet_tls_stream *tls = NULL;
        const nethernet_tls_server server = {.profile = setup->tls, .remote = &setup->remote, .name = server_name};
        status = request_server_name(setup->host, server_name, sizeof(server_name))
                     ? nethernet_tls_stream_connect(allocator, nethernet_worker_loop(worker), &server, &request_events,
                                                    request, &tls)
                     : NETHERNET_STATUS_INVALID_ARGUMENT;
        request->stream = status == NETHERNET_STATUS_OK ? nethernet_byte_stream_for_tls(tls) : request->stream;
    } else if (status == NETHERNET_STATUS_OK) {
        nethernet_tcp_stream *tcp = NULL;
        status = nethernet_tcp_stream_connect(nethernet_worker_loop(worker), &setup->remote, &request_events, request,
                                              &tcp);
        request->stream = status == NETHERNET_STATUS_OK ? nethernet_byte_stream_for_tcp(tcp) : request->stream;
    }

    if (status != NETHERNET_STATUS_OK) {
        request_free(request);

        return status;
    }

    request->stream_open = true;
    nethernet_worker_track(worker, &request->operation, request_abort);
    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &request->timer,
                              nethernet_monotonic_clock_now_ms() + setup->timeout_ms);
    *out_request = request;

    return NETHERNET_STATUS_OK;
}

void nethernet_http_request_cancel(nethernet_http_request *request)
{
    request_close_stream(request);
    request_free(request);
}
