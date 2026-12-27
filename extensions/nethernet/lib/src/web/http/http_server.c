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
 * @file http_server.c
 * @brief Minimal HTTP/1.1 server over TCP or TLS.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_server.h"

#include "core/address/address_compare.h"
#include "core/encoding/text_builder.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/net/byte_stream/byte_stream.h"
#include "platform/net/tcp_listener/tcp_listener.h"
#include "platform/runtime/worker.h"
#include "security/tls/tls_stream.h"
#include "web/http/http_reader.h"
#include "web/http/http_writer.h"

/* Connections the system holds until they are accepted. */
#define HTTP_SERVER_BACKLOG 128u

typedef enum exchange_state { EXCHANGE_READING = 0, EXCHANGE_HANDLING } exchange_state;

struct nethernet_http_server {
    const nethernet_allocator *allocator;
    nethernet_worker *worker;
    nethernet_http_server_config config;
    nethernet_http_request_handler handler;
    void *context;
    nethernet_tcp_listener *listener;
    nethernet_address local;
    size_t exchange_count;
    bool closing;
    nethernet_http_exchange *exchanges;
};

struct nethernet_http_exchange {
    nethernet_http_server *server;
    nethernet_http_exchange *previous;
    nethernet_http_exchange *next;
    nethernet_byte_stream stream;
    bool stream_open;
    exchange_state state;
    nethernet_address remote;
    nethernet_timer timer;
    nethernet_http_reader reader;
};

static void server_free_if_done(nethernet_http_server *server)
{
    if (server->closing && server->exchange_count == 0) {
        nethernet_release(server->allocator, server, sizeof(*server));
    }
}

static void exchange_unlink(nethernet_http_exchange *exchange)
{
    if (exchange->previous != NULL) {
        exchange->previous->next = exchange->next;
    } else {
        exchange->server->exchanges = exchange->next;
    }

    if (exchange->next != NULL) {
        exchange->next->previous = exchange->previous;
    }
}

static void exchange_free(nethernet_http_exchange *exchange)
{
    nethernet_http_server *server = exchange->server;
    exchange_unlink(exchange);
    nethernet_timer_wheel_cancel(nethernet_worker_timers(server->worker), &exchange->timer);
    nethernet_http_reader_release(&exchange->reader);
    nethernet_release(server->allocator, exchange, sizeof(*exchange));
    --server->exchange_count;
    server_free_if_done(server);
}

void nethernet_http_exchange_respond(nethernet_http_exchange *exchange, const uint16_t status, const char *content_type,
                                     const void *body, const size_t body_size)
{
    nethernet_http_exchange_respond_with(exchange, status, content_type, NULL, body, body_size);
}

void nethernet_http_exchange_respond_with(nethernet_http_exchange *exchange, const uint16_t status,
                                          const char *content_type, const char *headers, const void *body,
                                          const size_t body_size)
{
    if (exchange->stream_open) {
        char head[NETHERNET_HTTP_RESPONSE_HEAD_LIMIT];
        nethernet_text_builder builder;
        nethernet_text_builder_init(&builder, head, sizeof(head));
        nethernet_http_write_response_head(&builder, status, content_type, body_size, headers);

        if (nethernet_text_builder_finish(&builder) &&
            nethernet_byte_stream_write(exchange->stream, head, builder.size) == NETHERNET_STATUS_OK && body_size > 0) {
            (void)nethernet_byte_stream_write(exchange->stream, body, body_size);
        }

        exchange->stream_open = false;
        nethernet_byte_stream_close_after_flush(exchange->stream);
    }

    exchange_free(exchange);
}

nethernet_address nethernet_http_exchange_remote_address(const nethernet_http_exchange *exchange)
{
    return exchange->remote;
}

static void exchange_on_connected(void *context)
{
    (void)context;
}

static void exchange_on_data(void *context, const uint8_t *data, const size_t size)
{
    nethernet_http_exchange *exchange = context;

    if (exchange->state != EXCHANGE_READING) {
        return;
    }

    const nethernet_status status = nethernet_http_reader_feed(&exchange->reader, data, size);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_http_exchange_respond(exchange,
                                        status == NETHERNET_STATUS_MESSAGE_TOO_LARGE ? NETHERNET_HTTP_CONTENT_TOO_LARGE
                                                                                     : NETHERNET_HTTP_BAD_REQUEST,
                                        NULL, NULL, 0);

        return;
    }

    const nethernet_http_message *request = nethernet_http_reader_message(&exchange->reader);

    if (request == NULL) {
        return;
    }

    exchange->state = EXCHANGE_HANDLING;
    nethernet_timer_wheel_cancel(nethernet_worker_timers(exchange->server->worker), &exchange->timer);
    exchange->server->handler(exchange->server->context, exchange, request);
}

static void exchange_on_closed(void *context, const nethernet_status reason)
{
    nethernet_http_exchange *exchange = context;
    (void)reason;
    exchange->stream_open = false;

    if (exchange->state == EXCHANGE_READING) {
        exchange_free(exchange);
    }
}

static const nethernet_tcp_stream_events exchange_events = {
    .on_connected = exchange_on_connected,
    .on_data = exchange_on_data,
    .on_closed = exchange_on_closed,
};

static void exchange_timed_out(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_http_exchange_respond(context, NETHERNET_HTTP_REQUEST_TIMEOUT, NULL, NULL, 0);
}

/* Few connections are open at once, so they are simply counted. */
static bool server_address_full(const nethernet_http_server *server, const nethernet_address remote)
{
    size_t count = 0;

    if (server->config.connections_per_address == 0) {
        return false;
    }

    for (const nethernet_http_exchange *exchange = server->exchanges; exchange != NULL; exchange = exchange->next) {
        count += nethernet_address_same_site(&exchange->remote, &remote) ? 1u : 0u;
    }

    return count >= server->config.connections_per_address;
}

static void server_accept(void *context, nethernet_tcp_stream *tcp)
{
    nethernet_http_server *server = context;

    if (server->exchange_count >= server->config.connection_limit ||
        server_address_full(server, nethernet_tcp_stream_remote_address(tcp))) {
        nethernet_tcp_stream_close(tcp);

        return;
    }

    nethernet_http_exchange *exchange =
        nethernet_allocate_zeroed(server->allocator, sizeof(*exchange), _Alignof(nethernet_http_exchange));

    if (exchange == NULL) {
        nethernet_tcp_stream_close(tcp);

        return;
    }

    exchange->server = server;
    exchange->remote = nethernet_tcp_stream_remote_address(tcp);
    exchange->stream_open = true;
    nethernet_http_reader_init(&exchange->reader, server->allocator, NETHERNET_HTTP_READ_REQUEST,
                               server->config.request_limit);
    nethernet_timer_init(&exchange->timer, exchange_timed_out, exchange);

    if (server->config.tls != NULL) {
        nethernet_tls_stream *tls = NULL;

        if (nethernet_tls_stream_accept(server->allocator, server->config.tls, tcp, &exchange_events, exchange, &tls) !=
            NETHERNET_STATUS_OK) {
            nethernet_release(server->allocator, exchange, sizeof(*exchange));

            return;
        }

        exchange->stream = nethernet_byte_stream_for_tls(tls);
    } else {
        nethernet_tcp_stream_attach(tcp, &exchange_events, exchange);
        exchange->stream = nethernet_byte_stream_for_tcp(tcp);
    }

    ++server->exchange_count;
    exchange->next = server->exchanges;

    if (server->exchanges != NULL) {
        server->exchanges->previous = exchange;
    }

    server->exchanges = exchange;
    nethernet_timer_wheel_arm(nethernet_worker_timers(server->worker), &exchange->timer,
                              nethernet_monotonic_clock_now_ms() + server->config.request_timeout_ms);
}

nethernet_status nethernet_http_server_open(nethernet_worker *worker, const nethernet_allocator *allocator,
                                            const nethernet_http_server_config *config,
                                            const nethernet_http_request_handler handler, void *context,
                                            nethernet_http_server **out_server)
{
    *out_server = NULL;

    if (config == NULL || handler == NULL || config->request_limit == 0 || config->connection_limit == 0 ||
        (config->tls != NULL && !nethernet_tls_profile_is_server(config->tls))) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_http_server *server = nethernet_allocate_zeroed(allocator, sizeof(*server),
                                                              _Alignof(nethernet_http_server));

    if (server == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    *server = (nethernet_http_server){
        .allocator = allocator,
        .worker = worker,
        .config = *config,
        .handler = handler,
        .context = context,
    };
    nethernet_status status = nethernet_tcp_listener_open(nethernet_worker_loop(worker), &config->bind_address,
                                                          HTTP_SERVER_BACKLOG,
                                                          server_accept, server, &server->listener);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_tcp_listener_local_address(server->listener, &server->local);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tcp_listener_close(server->listener);
        nethernet_release(allocator, server, sizeof(*server));

        return status;
    }

    *out_server = server;

    return NETHERNET_STATUS_OK;
}

nethernet_address nethernet_http_server_local_address(const nethernet_http_server *server)
{
    return server->local;
}

void nethernet_http_server_close(nethernet_http_server *server)
{
    if (server == NULL) {
        return;
    }

    nethernet_tcp_listener_close(server->listener);
    server->listener = NULL;
    server->closing = true;
    ++server->exchange_count;

    for (nethernet_http_exchange *exchange = server->exchanges; exchange != NULL;) {
        nethernet_http_exchange *const next = exchange->next;

        if (exchange->state == EXCHANGE_READING) {
            exchange->stream_open = false;
            nethernet_byte_stream_close(exchange->stream);
            exchange_free(exchange);
        }

        exchange = next;
    }

    --server->exchange_count;
    server_free_if_done(server);
}
