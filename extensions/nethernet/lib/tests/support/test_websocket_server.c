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
 * @file test_websocket_server.c
 * @brief Minimal WebSocket server for tests: accepts connections, answers the handshake and exchanges text frames.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "test_websocket_server.h"

#include <stdio.h>
#include <string.h>

#include "core/encoding/base64.h"
#include "core/memory/allocation.h"
#include "platform/net/tcp_listener/tcp_listener.h"
#include "platform/net/tcp_stream/tcp_stream.h"
#include "security/crypto/digest.h"
#include "web/websocket/websocket_frame.h"

#define TEST_PEER_LIMIT 8

struct test_websocket_peer {
    test_websocket_server *server;
    nethernet_tcp_stream *stream;
    bool open;
    bool upgraded;
    char head[8192];
    size_t head_size;
    char request[8192];
    nethernet_websocket_reader reader;
};

struct test_websocket_server {
    const nethernet_allocator *allocator;
    nethernet_tcp_listener *listener;
    test_websocket_handler handler;
    void *context;
    uint16_t port;
    int handshakes;
    char last_request[8192];
    test_websocket_peer peers[TEST_PEER_LIMIT];
    test_websocket_peer *latest;
};

static void peer_send(test_websocket_peer *peer, const nethernet_websocket_opcode opcode, const void *data,
                      const size_t size)
{
    uint8_t frame[70000];
    size_t frame_size = 0;

    if (peer->open &&
        nethernet_websocket_frame_write(opcode, data, size, NULL, frame, sizeof(frame), &frame_size) ==
        NETHERNET_STATUS_OK) {
        (void)nethernet_tcp_stream_write(peer->stream, frame, frame_size);
    }
}

static void peer_on_message(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                            const size_t size)
{
    test_websocket_peer *peer = context;
    const nethernet_allocator *allocator = peer->server->allocator;
    (void)opcode;
    char *text = nethernet_allocate(allocator, size + 1, 1);

    if (text == NULL) {
        return;
    }

    if (size > 0) {
        memcpy(text, data, size);
    }

    text[size] = '\0';
    peer->server->handler(peer->server->context, peer, text, size);
    nethernet_release(allocator, text, size + 1);
}

static void peer_on_control(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                            const size_t size)
{
    test_websocket_peer *peer = context;

    if (opcode == NETHERNET_WEBSOCKET_PING) {
        peer_send(peer, NETHERNET_WEBSOCKET_PONG, data, size);
    }
}

static const nethernet_websocket_reader_events peer_reader_events = {
    .on_message = peer_on_message,
    .on_control = peer_on_control,
};

static void peer_answer(test_websocket_peer *peer, const size_t head_size)
{
    const char *key = strstr(peer->head, "Sec-WebSocket-Key: ");
    char joined[128];
    uint8_t digest[NETHERNET_SHA1_SIZE];
    char accept[64];
    char response[512];
    memcpy(peer->server->last_request, peer->head, head_size);
    peer->server->last_request[head_size] = '\0';
    memcpy(peer->request, peer->head, head_size);
    peer->request[head_size] = '\0';

    if (key == NULL) {
        nethernet_tcp_stream_close(peer->stream);
        peer->open = false;

        return;
    }

    snprintf(joined, sizeof(joined), "%.24s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key + 19);
    (void)nethernet_digest_sha1(joined, strlen(joined), digest);
    accept[nethernet_base64_encode(digest, sizeof(digest), NETHERNET_BASE64_STANDARD, accept, sizeof(accept))] = '\0';
    const int size = snprintf(response, sizeof(response),
                              "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                              "Sec-WebSocket-Accept: %s\r\n\r\n",
                              accept);
    (void)nethernet_tcp_stream_write(peer->stream, response, (size_t)size);
    peer->upgraded = true;
    peer->server->handshakes++;
    peer->server->latest = peer;
}

static void peer_on_data(void *context, const uint8_t *data, const size_t size)
{
    test_websocket_peer *peer = context;

    if (peer->upgraded) {
        (void)nethernet_websocket_reader_feed(&peer->reader, data, size);

        return;
    }

    const size_t take =
        size < sizeof(peer->head) - 1 - peer->head_size ? size : sizeof(peer->head) - 1 - peer->head_size;
    memcpy(peer->head + peer->head_size, data, take);
    peer->head_size += take;
    peer->head[peer->head_size] = '\0';
    const char *end = strstr(peer->head, "\r\n\r\n");

    if (end != NULL) {
        const size_t head_size = (size_t)(end + 4 - peer->head);
        peer_answer(peer, head_size);

        if (peer->upgraded && peer->head_size > head_size) {
            (void)nethernet_websocket_reader_feed(&peer->reader, (const uint8_t *)peer->head + head_size,
                                                  peer->head_size - head_size);
        }
    }
}

static void peer_on_closed(void *context, const nethernet_status reason)
{
    (void)reason;
    test_websocket_peer *peer = context;
    peer->open = false;
    nethernet_websocket_reader_release(&peer->reader);

    if (peer->server->latest == peer) {
        peer->server->latest = NULL;
    }
}

static const nethernet_tcp_stream_events peer_events = {
    .on_connected = NULL,
    .on_data = peer_on_data,
    .on_closed = peer_on_closed,
};

static void server_accept(void *context, nethernet_tcp_stream *stream)
{
    test_websocket_server *server = context;

    for (int index = 0; index < TEST_PEER_LIMIT; ++index) {
        test_websocket_peer *peer = &server->peers[index];

        if (!peer->open) {
            memset(peer, 0, sizeof(*peer));
            peer->server = server;
            peer->stream = stream;
            peer->open = true;
            nethernet_websocket_reader_init(&peer->reader, server->allocator, 1u << 20, true, &peer_reader_events,
                                            peer);
            nethernet_tcp_stream_attach(stream, &peer_events, peer);

            return;
        }
    }

    nethernet_tcp_stream_close(stream);
}

test_websocket_server *test_websocket_server_open(nethernet_event_loop *loop, const nethernet_allocator *allocator,
                                                  const test_websocket_handler handler, void *context)
{
    test_websocket_server *server = nethernet_allocate_zeroed(allocator, sizeof(*server),
                                                              _Alignof(test_websocket_server));
    const nethernet_address bind = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    nethernet_address local;
    server->allocator = allocator;
    server->handler = handler;
    server->context = context;

    if (nethernet_tcp_listener_open(loop, &bind, 16, server_accept, server, &server->listener) != NETHERNET_STATUS_OK ||
        nethernet_tcp_listener_local_address(server->listener, &local) != NETHERNET_STATUS_OK) {
        return NULL;
    }

    server->port = local.port;

    return server;
}

uint16_t test_websocket_server_port(const test_websocket_server *server)
{
    return server->port;
}

const char *test_websocket_server_last_request(const test_websocket_server *server)
{
    return server->last_request;
}

int test_websocket_server_handshakes(const test_websocket_server *server)
{
    return server->handshakes;
}

test_websocket_peer *test_websocket_server_peer(test_websocket_server *server)
{
    return server->latest;
}

const char *test_websocket_peer_request(const test_websocket_peer *peer)
{
    return peer->request;
}

void test_websocket_server_each(test_websocket_server *server, void (*visit)(test_websocket_peer *peer, void *context),
                                void *context)
{
    for (int index = 0; index < TEST_PEER_LIMIT; ++index) {
        if (server->peers[index].open && server->peers[index].upgraded) {
            visit(&server->peers[index], context);
        }
    }
}

void test_websocket_server_send(test_websocket_peer *peer, const char *text)
{
    peer_send(peer, NETHERNET_WEBSOCKET_TEXT, text, strlen(text));
}

void test_websocket_server_drop(test_websocket_peer *peer, const uint16_t code)
{
    const uint8_t payload[2] = {(uint8_t)(code >> 8), (uint8_t)code};
    peer_send(peer, NETHERNET_WEBSOCKET_CLOSE, payload, sizeof(payload));
    nethernet_tcp_stream_close_after_flush(peer->stream);
    peer->open = false;
    nethernet_websocket_reader_release(&peer->reader);

    if (peer->server->latest == peer) {
        peer->server->latest = NULL;
    }
}

void test_websocket_server_close(test_websocket_server *server)
{
    nethernet_tcp_listener_close(server->listener);

    for (int index = 0; index < TEST_PEER_LIMIT; ++index) {
        if (server->peers[index].open) {
            nethernet_tcp_stream_close(server->peers[index].stream);
            nethernet_websocket_reader_release(&server->peers[index].reader);
            server->peers[index].open = false;
        }
    }

    nethernet_release(server->allocator, server, sizeof(*server));
}
