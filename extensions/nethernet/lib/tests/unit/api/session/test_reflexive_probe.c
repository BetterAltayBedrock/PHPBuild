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
 * @file test_reflexive_probe.c
 * @brief Tests of the public address discovery of a session port against a STUN server on loopback.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/runtime.h"
#include "api/session/session_port.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/udp_socket/udp_socket.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "test_stun_server.h"
#include "unity.h"

/* Answers Binding requests with a fixed public address, or with the real source when asked to echo. */
typedef struct stun_double {
    nethernet_udp_socket *socket;
    nethernet_address local;
    int requests;
    int ignore;
    bool echo;
} stun_double;

static nethernet_runtime *runtime;
static nethernet_worker *worker;
static stun_double server;
static nethernet_session_port *port;
static int changes;

static void stun_receive(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    stun_double *self = context;
    uint8_t response[64];
    const size_t response_size =
        test_stun_answer(data, size, self->echo ? source : &test_stun_public_address, response, sizeof(response));

    if (response_size == 0 || self->requests++ < self->ignore) {
        return;
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_send(self->socket, source, response, response_size));
}

static void on_change(void *context)
{
    (void)context;
    changes++;
}

static void poll_until(const int *value, const int expected, const uint64_t limit_ms)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + limit_ms;

    while (*value < expected && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }
}

static nethernet_ice_server_url server_url(const uint16_t port_number)
{
    const nethernet_ice_server_url url = {.host = "127.0.0.1", .port = port_number};

    return url;
}

static size_t reflexive_count(nethernet_ice_candidate *found)
{
    nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
    const size_t count = nethernet_session_port_candidates(port, candidates, NETHERNET_SESSION_PORT_CANDIDATE_LIMIT);
    size_t reflexive = 0;

    for (size_t index = 0; index < count; ++index) {
        if (candidates[index].type == NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE) {
            *found = candidates[index];
            ++reflexive;
        }
    }

    return reflexive;
}

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    worker = nethernet_runtime_worker_at(runtime, 0);
    memset(&server, 0, sizeof(server));
    changes = 0;
    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_open(nethernet_worker_loop(worker), &loopback, &options, stun_receive,
                                                    &server, &server.socket));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_local_address(server.socket, &server.local));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_open(worker, nethernet_runtime_allocator(runtime), &loopback, NULL, 0,
                                                      &port));
    nethernet_session_port_watch_candidates(port, on_change, NULL);
}

void tearDown(void)
{
    nethernet_session_port_release(port);
    nethernet_udp_socket_close(server.socket);
    nethernet_runtime_destroy(runtime);
}

static void test_public_address_becomes_a_reflexive_candidate(void)
{
    const nethernet_ice_server_url url = server_url(server.local.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_add_stun_server(port, nethernet_runtime_name_resolver(runtime), &url));
    poll_until(&changes, 1, 5000);
    TEST_ASSERT_EQUAL_INT(1, changes);
    nethernet_ice_candidate found = {0};
    TEST_ASSERT_EQUAL_size_t(1, reflexive_count(&found));
    TEST_ASSERT_EQUAL_UINT16(40000, found.address.port);
    TEST_ASSERT_EQUAL_MEMORY(test_stun_public_address.ip, found.address.ip, 4);
    nethernet_ice_candidate first;
    TEST_ASSERT_EQUAL_size_t(1, nethernet_session_port_candidates(port, &first, 1));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_CANDIDATE_HOST, first.type);
    TEST_ASSERT_TRUE(first.priority > found.priority);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_add_stun_server(port, nethernet_runtime_name_resolver(runtime), &url));
    TEST_ASSERT_EQUAL_INT(1, server.requests);
}

static void test_lost_requests_are_sent_again(void)
{
    server.ignore = 2;
    const nethernet_ice_server_url url = server_url(server.local.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_add_stun_server(port, nethernet_runtime_name_resolver(runtime), &url));
    const uint64_t started = nethernet_monotonic_clock_now_ms();
    poll_until(&changes, 1, 5000);
    TEST_ASSERT_EQUAL_INT(1, changes);
    TEST_ASSERT_EQUAL_INT(3, server.requests);
    TEST_ASSERT_TRUE(nethernet_monotonic_clock_now_ms() - started >= 1400);
}

static void test_address_equal_to_a_host_candidate_adds_nothing(void)
{
    server.echo = true;
    const nethernet_ice_server_url url = server_url(server.local.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_add_stun_server(port, nethernet_runtime_name_resolver(runtime), &url));
    poll_until(&server.requests, 1, 5000);

    for (int round = 0; round < 20; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    nethernet_ice_candidate found;
    TEST_ASSERT_EQUAL_INT(0, changes);
    TEST_ASSERT_EQUAL_size_t(0, reflexive_count(&found));
    TEST_ASSERT_EQUAL_INT(1, server.requests);
}

static void test_server_count_is_limited(void)
{
    nethernet_name_resolver *resolver = nethernet_runtime_name_resolver(runtime);

    for (uint16_t index = 0; index < 4; ++index) {
        nethernet_ice_server_url url = server_url((uint16_t)(9 + index));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_session_port_add_stun_server(port, resolver, &url));
    }

    const nethernet_ice_server_url extra = server_url(server.local.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED,
                          nethernet_session_port_add_stun_server(port, resolver, &extra));
    const nethernet_ice_server_url again = server_url(9);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_session_port_add_stun_server(port, resolver, &again));

    for (int round = 0; round < 10; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }
}

static void test_unresolvable_names_wait_for_the_retry(void)
{
    const nethernet_ice_server_url url = {.host = "name.invalid", .port = 3478};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_add_stun_server(port, nethernet_runtime_name_resolver(runtime), &url));

    for (int round = 0; round < 40; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_EQUAL_INT(0, changes);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_public_address_becomes_a_reflexive_candidate);
    RUN_TEST(test_lost_requests_are_sent_again);
    RUN_TEST(test_address_equal_to_a_host_candidate_adds_nothing);
    RUN_TEST(test_server_count_is_limited);
    RUN_TEST(test_unresolvable_names_wait_for_the_retry);

    return UNITY_END();
}
