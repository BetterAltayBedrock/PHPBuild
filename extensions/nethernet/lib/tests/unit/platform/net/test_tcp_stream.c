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
 * @file test_tcp_stream.c
 * @brief Tests for TCP listeners and streams on the loopback interface.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "platform/net/tcp_listener/tcp_listener.h"
#include "platform/net/tcp_stream/tcp_stream.h"
#include "counting_allocator.h"
#include "loop_runner.h"
#include "test_reset_connection.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_event_loop *loop;

enum { transfer_size = 3 * 1024 * 1024 };
static uint8_t transfer_pattern[transfer_size];

typedef struct endpoint {
    nethernet_tcp_stream *stream;
    bool connected;
    bool closed;
    nethernet_status close_reason;
    uint8_t *received;
    size_t received_size;
    size_t received_capacity;
    bool echo;
    bool close_after_first_data;
} endpoint;

static endpoint client;
static endpoint server;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));
    static uint8_t client_buffer[transfer_size];
    static uint8_t server_buffer[transfer_size];
    client = (endpoint){.received = client_buffer, .received_capacity = transfer_size};
    server = (endpoint){.received = server_buffer, .received_capacity = transfer_size};

    for (size_t index = 0; index < transfer_size; index++) {
        transfer_pattern[index] = (uint8_t)((index * 131) + (index / 7));
    }
}

void tearDown(void)
{
    nethernet_event_loop_destroy(loop);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

static void endpoint_on_connected(void *context)
{
    ((endpoint *)context)->connected = true;
}

static void endpoint_on_data(void *context, const uint8_t *data, const size_t size)
{
    endpoint *state = context;
    TEST_ASSERT_LESS_OR_EQUAL_size_t(state->received_capacity - state->received_size, size);
    memcpy(state->received + state->received_size, data, size);
    state->received_size += size;

    if (state->echo) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_stream_write(state->stream, data, size));
    }

    if (state->close_after_first_data) {
        nethernet_tcp_stream_close(state->stream);
        state->stream = NULL;
        state->closed = true;
    }
}

static void endpoint_on_closed(void *context, const nethernet_status reason)
{
    endpoint *state = context;
    state->closed = true;
    state->close_reason = reason;
    state->stream = NULL;
}

static const nethernet_tcp_stream_events endpoint_events = {
    .on_connected = endpoint_on_connected,
    .on_data = endpoint_on_data,
    .on_closed = endpoint_on_closed,
};

static void server_accept(void *context, nethernet_tcp_stream *stream)
{
    endpoint *state = context;
    state->stream = stream;
    state->connected = true;
    nethernet_tcp_stream_attach(stream, &endpoint_events, state);
}

static nethernet_tcp_listener *open_listener(nethernet_address *out_address)
{
    nethernet_address bind_address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:0", &bind_address));
    nethernet_tcp_listener *listener = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_listener_open(loop, &bind_address, 64, server_accept, &server, &listener));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_listener_local_address(listener, out_address));
    TEST_ASSERT_NOT_EQUAL_UINT16(0, out_address->port);

    return listener;
}

static bool both_connected(void *context)
{
    (void)context;

    return client.connected && server.connected;
}

static bool flag_closed(void *context)
{
    return ((endpoint *)context)->closed;
}

typedef struct size_goal {
    endpoint *state;
    size_t size;
} size_goal;

static bool reached_size(void *context)
{
    const size_goal *goal = context;

    return goal->state->received_size >= goal->size;
}

static void connect_pair(nethernet_tcp_listener **out_listener)
{
    nethernet_address address;
    *out_listener = open_listener(&address);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_stream_connect(loop, &address, &endpoint_events, &client, &client.stream));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, both_connected, NULL, 3000));
}

static void test_connects_and_exchanges_data(void)
{
    nethernet_tcp_listener *listener = NULL;
    connect_pair(&listener);
    server.echo = true;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_stream_write(client.stream, "hello", 5));
    size_goal goal = {.state = &client, .size = 5};
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, reached_size, &goal, 3000));
    TEST_ASSERT_EQUAL_MEMORY("hello", client.received, 5);

    const nethernet_address server_peer = nethernet_tcp_stream_remote_address(server.stream);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV4, server_peer.family);

    nethernet_tcp_stream_close(client.stream);
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, flag_closed, &server, 3000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, server.close_reason);
    nethernet_tcp_listener_close(listener);
}

static void test_large_transfer_with_backpressure(void)
{
    nethernet_tcp_listener *listener = NULL;
    connect_pair(&listener);
    nethernet_tcp_stream_set_queue_limit(client.stream, 256 * 1024);

    size_t sent = 0;
    size_goal goal = {.state = &server, .size = transfer_size};

    while (sent < transfer_size) {
        const size_t chunk = transfer_size - sent > 65536 ? 65536 : transfer_size - sent;
        const nethernet_status status = nethernet_tcp_stream_write(client.stream, transfer_pattern + sent, chunk);

        if (status == NETHERNET_STATUS_WOULD_BLOCK) {
            TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 10));

            continue;
        }

        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, status);
        sent += chunk;
    }

    TEST_ASSERT_TRUE(loop_runner_run_until(loop, reached_size, &goal, 10000));
    TEST_ASSERT_EQUAL_MEMORY(transfer_pattern, server.received, transfer_size);

    nethernet_tcp_stream_close(client.stream);
    nethernet_tcp_stream_close(server.stream);
    nethernet_tcp_listener_close(listener);
}

static void test_close_after_flush_delivers_everything(void)
{
    nethernet_tcp_listener *listener = NULL;
    connect_pair(&listener);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_stream_write(server.stream, transfer_pattern, transfer_size));
    nethernet_tcp_stream_close_after_flush(server.stream);
    server.stream = NULL;
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, flag_closed, &client, 10000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, client.close_reason);
    TEST_ASSERT_EQUAL_size_t(transfer_size, client.received_size);
    TEST_ASSERT_EQUAL_MEMORY(transfer_pattern, client.received, transfer_size);
    nethernet_tcp_listener_close(listener);
}

static void test_close_inside_a_data_callback(void)
{
    nethernet_tcp_listener *listener = NULL;
    connect_pair(&listener);
    server.close_after_first_data = true;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_stream_write(client.stream, "abc", 3));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, flag_closed, &client, 3000));
    TEST_ASSERT_NOT_EQUAL_INT(NETHERNET_STATUS_OK, client.close_reason);
    nethernet_tcp_listener_close(listener);
}

static void test_refused_connection_reports_the_reason(void)
{
    nethernet_address address;
    nethernet_tcp_listener *listener = open_listener(&address);
    nethernet_tcp_listener_close(listener);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 0));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_stream_connect(loop, &address, &endpoint_events, &client, &client.stream));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, flag_closed, &client, 5000));
    TEST_ASSERT_FALSE(client.connected);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CONNECTION_REFUSED, client.close_reason);
}

static void test_write_after_close_is_refused_and_limits_apply(void)
{
    nethernet_tcp_listener *listener = NULL;
    connect_pair(&listener);
    nethernet_tcp_stream_set_queue_limit(server.stream, 16);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_tcp_stream_write(server.stream, NULL, 4));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_stream_write(server.stream, NULL, 0));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK,
                          nethernet_tcp_stream_write(server.stream, transfer_pattern, 17));

    nethernet_tcp_stream_close(server.stream);
    nethernet_tcp_stream_close(client.stream);
    nethernet_tcp_listener_close(listener);
}

static void unused_accept(void *context, nethernet_tcp_stream *stream)
{
    (void)context;
    (void)stream;
}

static void test_listener_rejects_a_used_address(void)
{
    nethernet_address address;
    nethernet_tcp_listener *listener = open_listener(&address);
    nethernet_tcp_listener *second = NULL;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_ADDRESS_IN_USE,
                          nethernet_tcp_listener_open(loop, &address, 16, unused_accept, NULL, &second));
    TEST_ASSERT_NULL(second);
    nethernet_tcp_listener_close(listener);
}

static void test_accepted_stream_without_events_is_closed(void)
{
    nethernet_address bind_address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:0", &bind_address));
    nethernet_tcp_listener *listener = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_listener_open(loop, &bind_address, 16, unused_accept, NULL, &listener));
    nethernet_address address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_listener_local_address(listener, &address));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_stream_connect(loop, &address, &endpoint_events, &client, &client.stream));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, flag_closed, &client, 5000));
    nethernet_tcp_listener_close(listener);
}

enum { reset_connections = 6 };

typedef struct reset_tally {
    int accepted;
    int closed[reset_connections];
    int closed_total;
} reset_tally;

typedef struct reset_slot {
    reset_tally *tally;
    int index;
} reset_slot;

static reset_slot reset_slots[reset_connections];

static void reset_on_closed(void *context, const nethernet_status reason)
{
    const reset_slot *slot = context;
    TEST_ASSERT_NOT_EQUAL_INT(NETHERNET_STATUS_OK, reason);
    ++slot->tally->closed[slot->index];
    ++slot->tally->closed_total;
}

static const nethernet_tcp_stream_events reset_events = {.on_closed = reset_on_closed};

static void reset_accept(void *context, nethernet_tcp_stream *stream)
{
    reset_tally *tally = context;
    TEST_ASSERT_LESS_THAN_INT(reset_connections, tally->accepted);
    reset_slot *slot = &reset_slots[tally->accepted];
    *slot = (reset_slot){.tally = tally, .index = tally->accepted};
    ++tally->accepted;
    nethernet_tcp_stream_attach(stream, &reset_events, slot);
}

static bool every_reset_reported(void *context)
{
    return ((const reset_tally *)context)->closed_total >= reset_connections;
}

static void test_connection_reset_before_the_accept_reports_its_end(void)
{
    nethernet_address address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:0", &address));
    nethernet_tcp_listener *listener = NULL;
    reset_tally tally = {0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_listener_open(loop, &address, 16, reset_accept, &tally, &listener));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_listener_local_address(listener, &address));

    for (int index = 0; index < reset_connections; ++index) {
        TEST_ASSERT_TRUE(test_reset_connection(&address));
    }

    loop_runner_run_until(loop, every_reset_reported, &tally, 3000);
    TEST_ASSERT_EQUAL_INT(reset_connections, tally.accepted);

    for (int index = 0; index < reset_connections; ++index) {
        TEST_ASSERT_EQUAL_INT(1, tally.closed[index]);
    }

    nethernet_tcp_listener_close(listener);
}

static void greeting_accept(void *context, nethernet_tcp_stream *stream)
{
    server_accept(context, stream);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_stream_write(stream, "hi", 2));
}

static void test_stream_written_to_while_accepted_still_receives(void)
{
    nethernet_address address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:0", &address));
    nethernet_tcp_listener *listener = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_listener_open(loop, &address, 16, greeting_accept, &server, &listener));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_listener_local_address(listener, &address));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_stream_connect(loop, &address, &endpoint_events, &client, &client.stream));
    size_goal greeted = {.state = &client, .size = 2};
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, reached_size, &greeted, 3000));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_stream_write(client.stream, "hello", 5));
    size_goal answered = {.state = &server, .size = 5};
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, reached_size, &answered, 3000));

    nethernet_tcp_stream_close(client.stream);
    nethernet_tcp_stream_close(server.stream);
    nethernet_tcp_listener_close(listener);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_connects_and_exchanges_data);
    RUN_TEST(test_large_transfer_with_backpressure);
    RUN_TEST(test_close_after_flush_delivers_everything);
    RUN_TEST(test_close_inside_a_data_callback);
    RUN_TEST(test_refused_connection_reports_the_reason);
    RUN_TEST(test_write_after_close_is_refused_and_limits_apply);
    RUN_TEST(test_listener_rejects_a_used_address);
    RUN_TEST(test_accepted_stream_without_events_is_closed);
    RUN_TEST(test_connection_reset_before_the_accept_reports_its_end);
    RUN_TEST(test_stream_written_to_while_accepted_still_receives);

    return UNITY_END();
}
