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
 * @file test_stun_server.c
 * @brief STUN server double that reports a fixed public address.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "test_stun_server.h"

#include "core/concurrency/atomic.h"
#include "core/concurrency/thread/thread.h"
#include "core/memory/default_allocator.h"
#include "platform/net/event_loop/event_loop.h"
#include "platform/net/udp_socket/udp_socket.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"

const nethernet_address test_stun_public_address = {
    .family = NETHERNET_ADDRESS_IPV4,
    .port = 40000,
    .scope_id = 0,
    .ip = {203, 0, 113, 7},
};

struct test_stun_server {
    nethernet_event_loop *loop;
    nethernet_udp_socket *socket;
    nethernet_thread *thread;
    nethernet_address local;
    nethernet_atomic_u32 stop;
    nethernet_atomic_u32 requests;
};

static test_stun_server instance;

size_t test_stun_answer(const uint8_t *request, const size_t size, const nethernet_address *mapped, uint8_t *out,
                        const size_t capacity)
{
    nethernet_stun_message message;
    nethernet_stun_writer writer;
    size_t written = 0;

    if (nethernet_stun_message_parse(request, size, &message) != NETHERNET_STATUS_OK ||
        message.type != NETHERNET_STUN_BINDING_REQUEST) {
        return 0;
    }

    nethernet_stun_writer_begin(&writer, out, capacity, NETHERNET_STUN_BINDING_SUCCESS, message.transaction_id);
    nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, mapped);

    return nethernet_stun_writer_finish(&writer, true, &written) == NETHERNET_STATUS_OK ? written : 0;
}

static void server_receive(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    test_stun_server *server = context;
    uint8_t response[64];
    const size_t response_size = test_stun_answer(data, size, &test_stun_public_address, response, sizeof(response));

    if (response_size > 0 &&
        nethernet_udp_socket_send(server->socket, source, response, response_size) == NETHERNET_STATUS_OK) {
        nethernet_atomic_u32_fetch_add(&server->requests, 1);
    }
}

static void server_run(void *argument)
{
    const test_stun_server *server = argument;

    while (nethernet_atomic_u32_load(&server->stop) == 0) {
        nethernet_event_loop_prepare_wait(server->loop);
        (void)nethernet_event_loop_wait(server->loop, 20);
    }
}

test_stun_server *test_stun_server_start(void)
{
    test_stun_server *server = &instance;
    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    nethernet_atomic_u32_store(&server->stop, 0);
    nethernet_atomic_u32_store(&server->requests, 0);
    server->socket = NULL;
    server->thread = NULL;

    if (nethernet_event_loop_create(nethernet_default_allocator(), &server->loop) != NETHERNET_STATUS_OK) {
        return NULL;
    }

    if (nethernet_udp_socket_open(server->loop, &loopback, &options, server_receive, server, &server->socket) ==
            NETHERNET_STATUS_OK &&
        nethernet_udp_socket_local_address(server->socket, &server->local) == NETHERNET_STATUS_OK &&
        nethernet_thread_start(nethernet_default_allocator(), "test-stun", server_run, server, &server->thread) ==
            NETHERNET_STATUS_OK) {
        return server;
    }

    nethernet_udp_socket_close(server->socket);
    nethernet_event_loop_destroy(server->loop);

    return NULL;
}

uint16_t test_stun_server_port(const test_stun_server *server)
{
    return server->local.port;
}

uint32_t test_stun_server_requests(const test_stun_server *server)
{
    return nethernet_atomic_u32_load(&server->requests);
}

void test_stun_server_stop(test_stun_server *server)
{
    nethernet_atomic_u32_store(&server->stop, 1);
    nethernet_event_loop_wake(server->loop);
    nethernet_thread_join(server->thread);
    nethernet_udp_socket_close(server->socket);
    nethernet_event_loop_prepare_wait(server->loop);
    (void)nethernet_event_loop_wait(server->loop, 0);
    nethernet_event_loop_destroy(server->loop);
}
