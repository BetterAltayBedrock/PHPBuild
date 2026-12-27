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
 * @file websocket_client.c
 * @brief WebSocket client over TCP or TLS, with name resolution, opening handshake and automatic pongs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/websocket/websocket_client.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/encoding/text_builder.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/net/byte_stream/byte_stream.h"
#include "platform/net/tcp_stream/tcp_stream.h"
#include "security/crypto/random.h"
#include "security/tls/tls_stream.h"
#include "web/http/http_names.h"
#include "web/http/http_url.h"
#include "web/websocket/websocket_handshake.h"

typedef enum websocket_phase {
    WEBSOCKET_RESOLVING = 0,
    WEBSOCKET_CONNECTING,
    WEBSOCKET_HANDSHAKE,
    WEBSOCKET_OPEN,
} websocket_phase;

/* Addresses of the server, tried in order. */
typedef struct websocket_targets {
    nethernet_address addresses[NETHERNET_NAME_LOOKUP_ADDRESS_LIMIT]; /* Resolved addresses. */
    size_t count;                                                     /* Addresses known. */
    size_t next;                                                      /* Next address to try. */
} websocket_targets;

/* Text blocks a client owns. */
typedef struct websocket_texts {
    char *head;          /* Handshake request or response being assembled. */
    size_t head_size;    /* Bytes used in it. */
    char *strings;       /* Copies of the subprotocol and the headers. */
    size_t strings_size; /* Size of that block. */
} websocket_texts;

struct nethernet_websocket_client {
    const nethernet_allocator *allocator;
    nethernet_worker *worker;
    nethernet_websocket_client_events events;
    void *context;
    nethernet_websocket_client_setup setup;
    nethernet_http_url url;
    websocket_phase phase;
    nethernet_name_lookup *lookup;
    nethernet_byte_stream stream;
    bool stream_open;
    nethernet_timer timer;
    nethernet_websocket_reader reader;
    websocket_targets targets;
    char key[NETHERNET_WEBSOCKET_KEY_SIZE + 1];
    websocket_texts texts;
    unsigned int dispatching;
    bool released;
};

static void client_free(nethernet_websocket_client *client)
{
    nethernet_timer_wheel_cancel(nethernet_worker_timers(client->worker), &client->timer);
    nethernet_websocket_reader_release(&client->reader);

    if (client->texts.head != NULL) {
        nethernet_release(client->allocator, client->texts.head, NETHERNET_WEBSOCKET_HEAD_LIMIT);
    }

    if (client->texts.strings != NULL) {
        nethernet_release(client->allocator, client->texts.strings, client->texts.strings_size);
    }

    nethernet_release(client->allocator, client, sizeof(*client));
}

static void client_drop_transport(nethernet_websocket_client *client)
{
    if (client->lookup != NULL) {
        nethernet_name_lookup_cancel(client->lookup);
        client->lookup = NULL;
    }

    if (client->stream_open) {
        client->stream_open = false;
        nethernet_byte_stream_close(client->stream);
    }
}

/* Reports the end once; the client is freed now or when the current callback returns. */
static void client_finish(nethernet_websocket_client *client, const nethernet_status reason, const uint16_t close_code)
{
    if (client->released) {
        return;
    }

    client->released = true;
    client_drop_transport(client);
    nethernet_websocket_reader_stop(&client->reader);
    client->events.on_closed(client->context, reason, close_code);

    if (client->dispatching == 0) {
        client_free(client);
    }
}

static nethernet_status client_write_frame(nethernet_websocket_client *client, const nethernet_websocket_opcode opcode,
                                           const void *data, const size_t size)
{
    uint8_t mask[4];
    size_t frame_size = 0;

    if (nethernet_random_fill(mask, sizeof(mask)) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    (void)nethernet_websocket_frame_write(opcode, data, size, mask, NULL, 0, &frame_size);
    uint8_t *frame = nethernet_allocate(client->allocator, frame_size, 1);

    if (frame == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_status status = nethernet_websocket_frame_write(opcode, data, size, mask, frame, frame_size, &frame_size);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_byte_stream_write(client->stream, frame, frame_size);
    }

    nethernet_release(client->allocator, frame, frame_size);

    return status;
}

static void client_on_message(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                              const size_t size)
{
    const nethernet_websocket_client *client = context;

    if (!client->released) {
        client->events.on_message(client->context, opcode, data, size);
    }
}

static void client_on_control(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                              const size_t size)
{
    nethernet_websocket_client *client = context;

    if (client->released) {
        return;
    }

    if (opcode == NETHERNET_WEBSOCKET_PING) {
        (void)client_write_frame(client, NETHERNET_WEBSOCKET_PONG, data, size);
    } else if (opcode == NETHERNET_WEBSOCKET_CLOSE) {
        const uint16_t code = size >= 2 ? (uint16_t)((unsigned int)data[0] << 8 | data[1]) : 0;
        (void)client_write_frame(client, NETHERNET_WEBSOCKET_CLOSE, data, size >= 2 ? 2 : 0);
        client_finish(client, NETHERNET_STATUS_CLOSED, code);
    }
}

static const nethernet_websocket_reader_events client_reader_events = {
    .on_message = client_on_message,
    .on_control = client_on_control,
};

static void client_feed(nethernet_websocket_client *client, const uint8_t *data, const size_t size)
{
    const nethernet_status status = nethernet_websocket_reader_feed(&client->reader, data, size);

    if (status != NETHERNET_STATUS_OK) {
        client_finish(client, status, 0);
    }
}

/* Collects the response head; the bytes after the blank line are frames. */
static void client_on_handshake_data(nethernet_websocket_client *client, const uint8_t *data, const size_t size)
{
    const size_t room = NETHERNET_WEBSOCKET_HEAD_LIMIT - client->texts.head_size;
    const size_t take = size < room ? size : room;
    memcpy(client->texts.head + client->texts.head_size, data, take);
    const size_t previous = client->texts.head_size;
    client->texts.head_size += take;
    const char *end = NULL;

    for (size_t index = previous > 3 ? previous - 3 : 0; index + 3 < client->texts.head_size && end == NULL; ++index) {
        if (memcmp(client->texts.head + index, NETHERNET_HTTP_HEAD_END, 4) == 0) {
            end = client->texts.head + index + 4;
        }
    }

    if (end == NULL) {
        if (client->texts.head_size == NETHERNET_WEBSOCKET_HEAD_LIMIT) {
            client_finish(client, NETHERNET_STATUS_MALFORMED, 0);
        }

        return;
    }

    int code = 0;
    const size_t head_size = (size_t)(end - client->texts.head);
    const nethernet_status status = nethernet_websocket_handshake_check(client->texts.head, head_size, client->key,
                                                                        &code);

    if (status != NETHERNET_STATUS_OK) {
        client_finish(client, status, 0);

        return;
    }

    client->phase = WEBSOCKET_OPEN;
    nethernet_timer_wheel_cancel(nethernet_worker_timers(client->worker), &client->timer);
    const size_t consumed = head_size - previous;
    client->events.on_open(client->context);

    if (!client->released && size > consumed) {
        client_feed(client, data + consumed, size - consumed);
    }
}

static void client_on_data(void *context, const uint8_t *data, const size_t size)
{
    nethernet_websocket_client *client = context;
    ++client->dispatching;

    if (client->phase == WEBSOCKET_HANDSHAKE) {
        client_on_handshake_data(client, data, size);
    } else if (client->phase == WEBSOCKET_OPEN) {
        client_feed(client, data, size);
    }

    if (--client->dispatching == 0 && client->released) {
        client_free(client);
    }
}

static nethernet_status client_connect_next(nethernet_websocket_client *client);

static void client_on_stream_closed(void *context, const nethernet_status reason)
{
    nethernet_websocket_client *client = context;
    client->stream_open = false;

    if (client->phase == WEBSOCKET_CONNECTING && client->targets.next < client->targets.count &&
        (reason == NETHERNET_STATUS_CONNECTION_REFUSED || reason == NETHERNET_STATUS_UNREACHABLE) &&
        client_connect_next(client) == NETHERNET_STATUS_OK) {
        return;
    }

    client_finish(client, reason == NETHERNET_STATUS_OK ? NETHERNET_STATUS_CONNECTION_RESET : reason, 0);
}

static void client_on_connected(void *context)
{
    nethernet_websocket_client *client = context;
    char request[4096];
    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, request, sizeof(request));
    nethernet_websocket_handshake_write(&builder, client->url.authority, client->url.target, client->key,
                                        client->setup.subprotocol, client->setup.headers);

    if (!nethernet_text_builder_finish(&builder)) {
        client_finish(client, NETHERNET_STATUS_INVALID_ARGUMENT, 0);

        return;
    }

    client->phase = WEBSOCKET_HANDSHAKE;
    const nethernet_status status = nethernet_byte_stream_write(client->stream, request, builder.size);

    if (status != NETHERNET_STATUS_OK) {
        client_finish(client, status, 0);
    }
}

static const nethernet_tcp_stream_events client_stream_events = {
    .on_connected = client_on_connected,
    .on_data = client_on_data,
    .on_closed = client_on_stream_closed,
};

static nethernet_status client_connect_next(nethernet_websocket_client *client)
{
    nethernet_status status = NETHERNET_STATUS_UNREACHABLE;
    client->phase = WEBSOCKET_CONNECTING;

    while (status != NETHERNET_STATUS_OK && client->targets.next < client->targets.count) {
        const nethernet_address *remote = &client->targets.addresses[client->targets.next++];

        if (client->url.https) {
            nethernet_tls_stream *tls = NULL;
            status = nethernet_tls_stream_connect(
                client->allocator, nethernet_worker_loop(client->worker),
                &(nethernet_tls_server){.profile = client->setup.tls, .remote = remote, .name = client->url.host},
                &client_stream_events, client, &tls);
            client->stream = status == NETHERNET_STATUS_OK ? nethernet_byte_stream_for_tls(tls) : client->stream;
        } else {
            nethernet_tcp_stream *tcp = NULL;
            status = nethernet_tcp_stream_connect(nethernet_worker_loop(client->worker), remote, &client_stream_events,
                                                  client, &tcp);
            client->stream = status == NETHERNET_STATUS_OK ? nethernet_byte_stream_for_tcp(tcp) : client->stream;
        }
    }

    client->stream_open = status == NETHERNET_STATUS_OK;

    return status;
}

static void client_on_addresses(void *context, nethernet_status status, const nethernet_address *addresses,
                                const size_t count)
{
    nethernet_websocket_client *client = context;
    client->lookup = NULL;

    if (status == NETHERNET_STATUS_OK) {
        memcpy(client->targets.addresses, addresses, count * sizeof(nethernet_address));
        client->targets.count = count;
        status = client_connect_next(client);
    }

    if (status != NETHERNET_STATUS_OK) {
        client_finish(client, status, 0);
    }
}

static void client_timed_out(nethernet_timer *timer, void *context)
{
    (void)timer;
    client_finish(context, NETHERNET_STATUS_TIMED_OUT, 0);
}

/* The HTTP URL parser reads ws and wss once they are spelled as http and https. */
static nethernet_status client_parse_url(nethernet_websocket_client *client, const char *url)
{
    char converted[NETHERNET_HTTP_URL_TARGET_LIMIT + NETHERNET_HTTP_URL_HOST_LIMIT + 16];
    const bool secure = strncmp(url, NETHERNET_URL_PREFIX_WSS, NETHERNET_LITERAL_LENGTH(NETHERNET_URL_PREFIX_WSS)) == 0;

    if (!secure && strncmp(url, NETHERNET_URL_PREFIX_WS, NETHERNET_LITERAL_LENGTH(NETHERNET_URL_PREFIX_WS)) != 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const size_t prefix =
        secure ? NETHERNET_LITERAL_LENGTH(NETHERNET_URL_PREFIX_WSS) : NETHERNET_LITERAL_LENGTH(NETHERNET_URL_PREFIX_WS);
    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, converted, sizeof(converted));
    nethernet_text_builder_append_string(&builder, secure ? NETHERNET_URL_PREFIX_HTTPS : NETHERNET_URL_PREFIX_HTTP);
    nethernet_text_builder_append_string(&builder, url + prefix);

    return nethernet_text_builder_finish(&builder) &&
           nethernet_http_url_parse(converted, &client->url) == NETHERNET_STATUS_OK ? NETHERNET_STATUS_OK
                                                                                    : NETHERNET_STATUS_INVALID_ARGUMENT;
}

/* Copies the subprotocol and headers into one block owned by the client. */
static nethernet_status client_copy_strings(nethernet_websocket_client *client,
                                            const nethernet_websocket_client_setup *setup)
{
    size_t subprotocol = 0;
    size_t headers = 0;
    client->setup = *setup;
    client->setup.url = NULL;

    if ((setup->subprotocol != NULL &&
         !nethernet_bounded_measure(setup->subprotocol, NETHERNET_TEXT_LIMIT, &subprotocol)) ||
        (setup->headers != NULL && !nethernet_bounded_measure(setup->headers, NETHERNET_TEXT_LIMIT, &headers))) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    /* Each copy keeps its terminator. */
    subprotocol += setup->subprotocol != NULL ? 1u : 0u;
    headers += setup->headers != NULL ? 1u : 0u;

    if (subprotocol + headers == 0) {
        return NETHERNET_STATUS_OK;
    }

    client->texts.strings_size = subprotocol + headers;
    client->texts.strings = nethernet_allocate(client->allocator, client->texts.strings_size, 1);

    if (client->texts.strings == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    client->setup.subprotocol = subprotocol > 0 ? memcpy(client->texts.strings, setup->subprotocol, subprotocol) : NULL;
    client->setup.headers = headers > 0 ? memcpy(client->texts.strings + subprotocol, setup->headers, headers) : NULL;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_websocket_client_connect(nethernet_name_resolver *resolver, nethernet_worker *worker,
                                                    const nethernet_allocator *allocator,
                                                    const nethernet_websocket_client_setup *setup,
                                                    const nethernet_websocket_client_events *events, void *context,
                                                    nethernet_websocket_client **out_client)
{
    *out_client = NULL;

    if (resolver == NULL || setup == NULL || setup->url == NULL || events == NULL || events->on_open == NULL ||
        events->on_message == NULL || events->on_closed == NULL || setup->message_limit == 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_websocket_client *client =
        nethernet_allocate_zeroed(allocator, sizeof(*client), _Alignof(nethernet_websocket_client));

    if (client == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    client->allocator = allocator;
    client->worker = worker;
    client->events = *events;
    client->context = context;
    nethernet_timer_init(&client->timer, client_timed_out, client);
    nethernet_websocket_reader_init(&client->reader, allocator, setup->message_limit, false, &client_reader_events,
                                    client);
    nethernet_status status = client_parse_url(client, setup->url);
    status = status == NETHERNET_STATUS_OK && client->url.https && setup->tls == NULL
                 ? NETHERNET_STATUS_INVALID_ARGUMENT
                 : status;

    if (status == NETHERNET_STATUS_OK) {
        status = client_copy_strings(client, setup);
    }

    if (status == NETHERNET_STATUS_OK) {
        client->texts.head = nethernet_allocate(allocator, NETHERNET_WEBSOCKET_HEAD_LIMIT, 1);
        status = client->texts.head == NULL ? NETHERNET_STATUS_OUT_OF_MEMORY
                                            : nethernet_websocket_handshake_key(client->key);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_name_lookup_start(resolver, worker, client->url.host, client->url.port, client_on_addresses,
                                             client, &client->lookup);
    }

    if (status != NETHERNET_STATUS_OK) {
        client_free(client);

        return status;
    }

    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &client->timer,
                              nethernet_monotonic_clock_now_ms() + setup->connect_timeout_ms);
    *out_client = client;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_websocket_client_send(nethernet_websocket_client *client,
                                                 const nethernet_websocket_opcode opcode, const void *data,
                                                 const size_t size)
{
    if (client->released || client->phase != WEBSOCKET_OPEN) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    if (opcode != NETHERNET_WEBSOCKET_TEXT && opcode != NETHERNET_WEBSOCKET_BINARY) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    return client_write_frame(client, opcode, data, size);
}

void nethernet_websocket_client_close(nethernet_websocket_client *client)
{
    if (client == NULL || client->released) {
        return;
    }

    client->released = true;

    if (client->phase == WEBSOCKET_OPEN && client->stream_open) {
        static const uint8_t normal[] = {NETHERNET_WEBSOCKET_CLOSE_NORMAL >> 8,
                                         NETHERNET_WEBSOCKET_CLOSE_NORMAL & 0xffu};
        (void)client_write_frame(client, NETHERNET_WEBSOCKET_CLOSE, normal, sizeof(normal));
        client->stream_open = false;
        nethernet_byte_stream_close_after_flush(client->stream);
    }

    client_drop_transport(client);
    nethernet_websocket_reader_stop(&client->reader);

    if (client->dispatching == 0) {
        client_free(client);
    }
}
