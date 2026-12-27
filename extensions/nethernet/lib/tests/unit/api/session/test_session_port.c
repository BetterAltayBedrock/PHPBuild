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
 * @file test_session_port.c
 * @brief Tests of the routing of datagrams to the sessions that share a UDP port.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/runtime.h"
#include "api/session/session_port.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/udp_socket/udp_socket.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "transport/ice/stun_writer.h"
#include "unity.h"

/* What an endpoint sends to the source of a STUN request while it handles it. */
typedef enum reaction { REACTION_NONE, REACTION_ANSWER, REACTION_CHECK } reaction;

/* Session double: counts what reaches it. */
typedef struct session_double {
    nethernet_session_port_endpoint endpoint;
    reaction reaction;
    int datagrams;
    int requests;
} session_double;

static const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {1, 2, 3};
static const uint8_t datagram[] = {23, 254, 253, 0};

static nethernet_runtime *runtime;
static nethernet_session_port *port;
static nethernet_udp_socket *remote;
static nethernet_address remote_address;
static session_double first;
static session_double second;

static size_t write_stun(uint8_t *out, const size_t capacity, const uint16_t type, const char *username)
{
    nethernet_stun_writer writer;
    size_t size = 0;

    nethernet_stun_writer_begin(&writer, out, capacity, type, transaction_id);

    if (username != NULL) {
        nethernet_stun_writer_add(&writer, NETHERNET_STUN_ATTRIBUTE_USERNAME, username, strlen(username));
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, true, &size));

    return size;
}

static void session_receive(void *context, const nethernet_ice_path path, const nethernet_address *source,
                            const uint8_t *data, const size_t size)
{
    session_double *self = context;
    (void)size;

    if (data[0] > 1) {
        self->datagrams++;

        return;
    }

    self->requests++;

    if (self->reaction == REACTION_NONE) {
        return;
    }

    uint8_t message[128];
    const uint16_t type =
        self->reaction == REACTION_ANSWER ? NETHERNET_STUN_BINDING_SUCCESS : NETHERNET_STUN_BINDING_REQUEST;
    const size_t message_size = write_stun(message, sizeof(message), type, NULL);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_send(port, &self->endpoint, path, source, message, message_size));
}

static void remote_receive(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    (void)context;
    (void)source;
    (void)data;
    (void)size;
}

static void poll_until(const int *value, const int expected)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;

    while (*value < expected && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_EQUAL_INT(expected, *value);
}

static void remote_send(const void *data, const size_t size)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_send(remote, nethernet_session_port_local_address(port), data, size));
}

/* Sends a datagram that only its source address can route and checks who gets it. */
static void expect_route(session_double *expected)
{
    const int total = first.datagrams + second.datagrams;
    const int before = expected->datagrams;
    int received = total;
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;

    remote_send(datagram, sizeof(datagram));

    while (received == total && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
        received = first.datagrams + second.datagrams;
    }

    TEST_ASSERT_EQUAL_INT(total + 1, received);
    TEST_ASSERT_EQUAL_INT(before + 1, expected->datagrams);
}

static void send_from(session_double *session)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_send(port, &session->endpoint, NETHERNET_ICE_PATH_DIRECT,
                                                      &remote_address, datagram, sizeof(datagram)));
}

static void request_second(const reaction reaction)
{
    uint8_t request[128];
    const size_t size = write_stun(request, sizeof(request), NETHERNET_STUN_BINDING_REQUEST, "bbbb:x");
    second.reaction = reaction;
    remote_send(request, size);
    poll_until(&second.requests, second.requests + 1);
}

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    nethernet_worker *worker = nethernet_runtime_worker_at(runtime, 0);
    memset(&first, 0, sizeof(first));
    memset(&second, 0, sizeof(second));
    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_open(nethernet_worker_loop(worker), &loopback, &options, remote_receive,
                                                    NULL, &remote));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_local_address(remote, &remote_address));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_open(worker, nethernet_runtime_allocator(runtime), &loopback, NULL, 0,
                                                      &port));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_attach(port, &first.endpoint, "aaaa", session_receive, &first));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_attach(port, &second.endpoint, "bbbb", session_receive, &second));
}

void tearDown(void)
{
    nethernet_session_port_detach(port, &second.endpoint);
    nethernet_session_port_detach(port, &first.endpoint);
    nethernet_session_port_release(port);
    nethernet_udp_socket_close(remote);
    nethernet_runtime_destroy(runtime);
}

static void test_sending_to_an_address_does_not_take_it_from_its_session(void)
{
    send_from(&first);
    expect_route(&first);
    send_from(&second);
    expect_route(&first);
}

static void test_an_answered_request_moves_the_address(void)
{
    send_from(&first);
    request_second(REACTION_ANSWER);
    expect_route(&second);

    /* The previous session cannot take it back by sending. */
    send_from(&first);
    expect_route(&second);
}

static void test_an_unanswered_request_leaves_the_address(void)
{
    send_from(&first);
    request_second(REACTION_NONE);
    expect_route(&first);
}

static void test_a_check_sent_while_handling_a_request_leaves_the_address(void)
{
    send_from(&first);
    request_second(REACTION_CHECK);
    expect_route(&first);
}

static void test_an_address_returns_to_use_when_its_session_leaves(void)
{
    send_from(&first);
    nethernet_session_port_detach(port, &first.endpoint);
    send_from(&second);
    expect_route(&second);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_attach(port, &first.endpoint, "aaaa", session_receive, &first));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sending_to_an_address_does_not_take_it_from_its_session);
    RUN_TEST(test_an_answered_request_moves_the_address);
    RUN_TEST(test_an_unanswered_request_leaves_the_address);
    RUN_TEST(test_a_check_sent_while_handling_a_request_leaves_the_address);
    RUN_TEST(test_an_address_returns_to_use_when_its_session_leaves);

    return UNITY_END();
}
