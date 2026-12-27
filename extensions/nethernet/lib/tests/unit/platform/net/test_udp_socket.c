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
 * @file test_udp_socket.c
 * @brief Tests for non-blocking UDP sockets on the loopback interface.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "platform/net/udp_socket/udp_socket.h"
#include "counting_allocator.h"
#include "loop_runner.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_event_loop *loop;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));
}

void tearDown(void)
{
    nethernet_event_loop_destroy(loop);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

typedef struct receiver {
    nethernet_udp_socket *socket;
    nethernet_address last_source;
    uint8_t last_data[8192];
    size_t last_size;
    int count;
    bool close_on_receive;
} receiver;

static void receiver_handle(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    receiver *state = context;
    state->last_source = *source;
    memcpy(state->last_data, data, size);
    state->last_size = size;
    state->count++;

    if (state->close_on_receive) {
        nethernet_udp_socket_close(state->socket);
        state->socket = NULL;
    }
}

static bool receiver_has(void *context)
{
    const receiver *state = context;

    return state->count > 0;
}

static nethernet_udp_socket *open_loopback(receiver *state)
{
    nethernet_address bind_address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:0", &bind_address));
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    nethernet_udp_socket *socket = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_open(loop, &bind_address, &options, receiver_handle, state, &socket));

    if (state != NULL) {
        state->socket = socket;
    }

    return socket;
}

static nethernet_address local_address_of(nethernet_udp_socket *socket)
{
    nethernet_address address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_local_address(socket, &address));

    return address;
}

static void test_exchanges_datagrams(void)
{
    receiver first = {0};
    receiver second = {0};
    nethernet_udp_socket *a = open_loopback(&first);
    nethernet_udp_socket *b = open_loopback(&second);
    const nethernet_address a_address = local_address_of(a);
    const nethernet_address b_address = local_address_of(b);
    TEST_ASSERT_NOT_EQUAL_UINT16(0, b_address.port);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(a, &b_address, "ping", 4));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, receiver_has, &second, 2000));
    TEST_ASSERT_EQUAL_size_t(4, second.last_size);
    TEST_ASSERT_EQUAL_MEMORY("ping", second.last_data, 4);
    TEST_ASSERT_TRUE(nethernet_address_equal(&a_address, &second.last_source));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(b, &second.last_source, "pong", 4));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, receiver_has, &first, 2000));
    TEST_ASSERT_EQUAL_MEMORY("pong", first.last_data, 4);

    nethernet_udp_socket_close(a);
    nethernet_udp_socket_close(b);
}

typedef struct burst_state {
    int count;
} burst_state;

static void burst_handle(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    (void)source;
    (void)data;
    (void)size;
    ((burst_state *)context)->count++;
}

static bool burst_complete(void *context)
{
    return ((burst_state *)context)->count >= 200;
}

static void test_receives_a_burst(void)
{
    burst_state state = {0};
    nethernet_address bind_address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:0", &bind_address));
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    options.receive_buffer_bytes = 1u << 20;
    nethernet_udp_socket *sink = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_open(loop, &bind_address, &options, burst_handle, &state, &sink));
    nethernet_udp_socket *source = open_loopback(NULL);
    const nethernet_address sink_address = local_address_of(sink);

    for (int index = 0; index < 200; index++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(source, &sink_address, "0123456789", 10));
    }

    TEST_ASSERT_TRUE(loop_runner_run_until(loop, burst_complete, &state, 3000));
    nethernet_udp_socket_close(source);
    nethernet_udp_socket_close(sink);
}

static void test_oversized_datagrams(void)
{
    receiver state = {0};
    nethernet_udp_socket *a = open_loopback(NULL);
    nethernet_udp_socket *b = open_loopback(&state);
    const nethernet_address b_address = local_address_of(b);
    static uint8_t large[70000];

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE,
                          nethernet_udp_socket_send(a, &b_address, large, sizeof(large)));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(a, &b_address, large, 4000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(a, &b_address, "tail", 4));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, receiver_has, &state, 2000));
    TEST_ASSERT_EQUAL_INT(1, state.count);
    TEST_ASSERT_EQUAL_size_t(4, state.last_size);

    nethernet_udp_socket_close(a);
    nethernet_udp_socket_close(b);
}

static void test_large_capacity_delivers_large_datagrams(void)
{
    receiver state = {0};
    nethernet_udp_socket *a = open_loopback(NULL);
    nethernet_address bind_address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:0", &bind_address));
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    options.datagram_capacity = 8192;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_open(loop, &bind_address, &options, receiver_handle, &state,
                                                    &state.socket));
    const nethernet_address b_address = local_address_of(state.socket);
    static uint8_t large[8192];
    memset(large, 0x5a, sizeof(large));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(a, &b_address, large, 6000));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, receiver_has, &state, 2000));
    TEST_ASSERT_EQUAL_size_t(6000, state.last_size);
    TEST_ASSERT_EQUAL_UINT8(0x5a, state.last_data[5999]);

    options.datagram_capacity = 1024;
    nethernet_udp_socket *refused = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_udp_socket_open(loop, &bind_address, &options, receiver_handle, &state, &refused));

    nethernet_udp_socket_close(a);
    nethernet_udp_socket_close(state.socket);
}

static void test_close_inside_the_handler(void)
{
    receiver state = {.close_on_receive = true};
    nethernet_udp_socket *a = open_loopback(NULL);
    nethernet_udp_socket *b = open_loopback(&state);
    const nethernet_address b_address = local_address_of(b);

    for (int index = 0; index < 5; index++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(a, &b_address, "x", 1));
    }

    TEST_ASSERT_TRUE(loop_runner_run_until(loop, receiver_has, &state, 2000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 20));
    TEST_ASSERT_EQUAL_INT(1, state.count);
    nethernet_udp_socket_close(a);
}

static void test_binding_a_used_port_fails(void)
{
    nethernet_udp_socket *a = open_loopback(NULL);
    const nethernet_address taken = local_address_of(a);
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    nethernet_udp_socket *b = NULL;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_ADDRESS_IN_USE,
                          nethernet_udp_socket_open(loop, &taken, &options, burst_handle, NULL, &b));
    TEST_ASSERT_NULL(b);
    nethernet_udp_socket_close(a);
}

static void test_dual_stack_socket_reaches_ipv4(void)
{
    nethernet_address any_ipv6;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("[::]:0", &any_ipv6));
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    receiver state = {0};
    nethernet_udp_socket *dual = NULL;

    if (nethernet_udp_socket_open(loop, &any_ipv6, &options, receiver_handle, &state, &dual) != NETHERNET_STATUS_OK) {
        TEST_IGNORE_MESSAGE("IPv6 is not available on this host");
    }

    receiver ipv4_state = {0};
    nethernet_udp_socket *ipv4 = open_loopback(&ipv4_state);
    const nethernet_address ipv4_address = local_address_of(ipv4);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(dual, &ipv4_address, "v4", 2));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, receiver_has, &ipv4_state, 2000));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_send(ipv4, &ipv4_state.last_source, "back", 4));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, receiver_has, &state, 2000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV4, state.last_source.family);
    TEST_ASSERT_TRUE(nethernet_address_equal(&ipv4_address, &state.last_source));

    nethernet_udp_socket_close(ipv4);
    nethernet_udp_socket_close(dual);
}

static void test_rejects_invalid_arguments(void)
{
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    const nethernet_address unspecified = {.family = NETHERNET_ADDRESS_UNSPECIFIED};
    nethernet_udp_socket *socket = NULL;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_udp_socket_open(loop, &unspecified, &options, burst_handle, NULL, &socket));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_udp_socket_open(loop, NULL, &options, burst_handle, NULL, &socket));

    nethernet_udp_socket *a = open_loopback(NULL);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_udp_socket_send(a, &unspecified, "x", 1));
    nethernet_udp_socket_close(a);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_exchanges_datagrams);
    RUN_TEST(test_receives_a_burst);
    RUN_TEST(test_oversized_datagrams);
    RUN_TEST(test_large_capacity_delivers_large_datagrams);
    RUN_TEST(test_close_inside_the_handler);
    RUN_TEST(test_binding_a_used_port_fails);
    RUN_TEST(test_dual_stack_socket_reaches_ipv4);
    RUN_TEST(test_rejects_invalid_arguments);

    return UNITY_END();
}
