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
 * @file test_dial_shutdown.c
 * @brief Tests that a runtime destroyed with dials, scans and queries in progress ends them at once and keeps nothing.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "nethernet/nethernet.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "counting_allocator.h"
#include "platform/net/tcp_listener/tcp_listener.h"
#include "platform/runtime/runtime_access.h"
#include "unity.h"

#define SHUTDOWN_LIMIT_MS     1000u  /* Far below the 5 s an event loop waits for sockets nobody closes. */
#define OPERATION_TIMEOUT_MS  60000u /* Nothing ends by itself during a test. */
#define ROUNDS_BEFORE_DESTROY 5

/* Starts an operation that reports to the outcome. */
typedef nethernet_status (*start_function)(nethernet_runtime *runtime);

typedef struct report {
    int calls;
    nethernet_status status;
    nethernet_close_reason reason;
} report;

static report outcome;
static nethernet_runtime *peer_runtime;
static nethernet_tcp_listener *peer_listener;
static nethernet_address peer; /* Accepts connections and never answers. */

static void on_peer_accept(void *context, nethernet_tcp_stream *stream)
{
    (void)context;
    nethernet_tcp_stream_close(stream);
}

void setUp(void)
{
    const nethernet_address any = {.family = NETHERNET_ADDRESS_IPV4, .ip = {127, 0, 0, 1}};
    nethernet_runtime_config config;

    outcome = (report){0};
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &peer_runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_listener_open(nethernet_worker_loop(nethernet_runtime_worker_at(peer_runtime,
                                                                                                        0)),
                                                      &any, 16, on_peer_accept, NULL, &peer_listener));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_listener_local_address(peer_listener, &peer));
}

void tearDown(void)
{
    nethernet_tcp_listener_close(peer_listener);
    nethernet_runtime_destroy(peer_runtime);
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    (void)session;
    (void)user;
    outcome.calls++;
    outcome.reason = reason;
}

static void on_scan_server(const nethernet_lan_server *server, void *user)
{
    (void)server;
    (void)user;
}

static void on_scan_done(const nethernet_status status, void *user)
{
    (void)user;
    outcome.calls++;
    outcome.status = status;
}

static void on_announcement(const nethernet_status status, const nethernet_announcement *announcement, void *user)
{
    (void)announcement;
    (void)user;
    outcome.calls++;
    outcome.status = status;
}

static nethernet_status start_scan(nethernet_runtime *runtime)
{
    nethernet_lan_scan_config config;

    nethernet_lan_scan_config_init(&config);
    config.broadcast_address = peer;
    config.duration_ms = OPERATION_TIMEOUT_MS;

    return nethernet_lan_scan(runtime, &config, on_scan_server, on_scan_done, NULL);
}

static nethernet_status start_query(nethernet_runtime *runtime)
{
    nethernet_endpoint_query_config config;

    nethernet_endpoint_query_config_init(&config);
    config.server_address = peer;
    config.host = "peer";
    config.timeout_ms = OPERATION_TIMEOUT_MS;

    return nethernet_endpoint_query(runtime, &config, on_announcement, NULL);
}

static nethernet_status start_dial(nethernet_runtime *runtime, const nethernet_turn_server *relay)
{
    nethernet_endpoint_dial_config config;

    nethernet_endpoint_dial_config_init(&config);
    config.server_address = peer;
    config.host = "peer";
    config.signaling_timeout_ms = OPERATION_TIMEOUT_MS;
    config.events.on_closed = on_closed;
    config.turn_servers = relay;
    config.turn_server_count = relay != NULL ? 1 : 0;

    return nethernet_endpoint_dial(runtime, &config);
}

static nethernet_status start_endpoint_dial(nethernet_runtime *runtime)
{
    return start_dial(runtime, NULL);
}

/* The offer waits for the relayed candidate, which the peer never grants. */
static nethernet_status start_relayed_dial(nethernet_runtime *runtime)
{
    char url[NETHERNET_ADDRESS_TEXT_CAPACITY + sizeof("turn:?transport=tcp")] = "turn:";
    const nethernet_turn_server relay = {.url = url, .username = "user", .password = "password"};

    TEST_ASSERT_GREATER_THAN_size_t(
        0, nethernet_address_format(&peer, url + strlen(url), NETHERNET_ADDRESS_TEXT_CAPACITY));
    memcpy(url + strlen(url), "?transport=tcp", sizeof("?transport=tcp"));

    return start_dial(runtime, &relay);
}

static nethernet_status start_lan_dial(nethernet_runtime *runtime)
{
    nethernet_lan_dial_config config;

    nethernet_lan_dial_config_init(&config);
    config.server_address = peer;
    config.server_network_id = 1;
    config.signaling_timeout_ms = OPERATION_TIMEOUT_MS;
    config.events.on_closed = on_closed;

    return nethernet_lan_dial(runtime, &config);
}

/* Destroys a runtime right after the start, when it is only queued, and once it waits for the peer. */
static void check_shutdown(const start_function start)
{
    for (int rounds = 0; rounds <= ROUNDS_BEFORE_DESTROY; rounds += ROUNDS_BEFORE_DESTROY) {
        counting_allocator counter;
        nethernet_runtime_config config;
        nethernet_runtime *runtime = NULL;

        outcome = (report){0};
        counting_allocator_reset(&counter);
        const nethernet_allocator allocator = counting_allocator_interface(&counter);
        nethernet_runtime_config_init(&config);
        config.allocator = &allocator;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, start(runtime));

        for (int round = 0; round < rounds; round++) {
            TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 2));
        }

        TEST_ASSERT_EQUAL_INT(0, outcome.calls);
        const uint64_t before = nethernet_monotonic_clock_now_ms();

        nethernet_runtime_destroy(runtime);
        TEST_ASSERT_LESS_THAN_UINT64(SHUTDOWN_LIMIT_MS, nethernet_monotonic_clock_now_ms() - before);
        TEST_ASSERT_EQUAL_INT(1, outcome.calls);
        TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
        TEST_ASSERT_FALSE(counter.size_mismatch);
    }
}

static void test_scan_ends_with_its_runtime(void)
{
    check_shutdown(start_scan);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, outcome.status);
}

static void test_query_ends_with_its_runtime(void)
{
    check_shutdown(start_query);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, outcome.status);
}

static void test_endpoint_dial_ends_with_its_runtime(void)
{
    check_shutdown(start_endpoint_dial);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_SIGNALING_FAILED, outcome.reason);
}

static void test_dial_that_waits_for_a_relay_ends_with_its_runtime(void)
{
    check_shutdown(start_relayed_dial);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_SIGNALING_FAILED, outcome.reason);
}

static void test_lan_dial_ends_with_its_runtime(void)
{
    check_shutdown(start_lan_dial);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_LOCAL, outcome.reason);
}

/* With threads, what runs on another worker ends too. */
static void test_dials_on_several_workers_end_with_the_runtime(void)
{
    nethernet_runtime_config config;
    nethernet_runtime *runtime = NULL;

    nethernet_runtime_config_init(&config);
    config.worker_count = 3;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));

    /* The workers have run the starts before the destruction stops them, or leave them queued: both must end. */
    for (int index = 0; index < 6; index++) {
        nethernet_lan_dial_config dial;

        nethernet_lan_dial_config_init(&dial);
        dial.server_address = peer;
        dial.server_network_id = 1;
        dial.signaling_timeout_ms = OPERATION_TIMEOUT_MS;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_dial(runtime, &dial));
    }

    const uint64_t before = nethernet_monotonic_clock_now_ms();

    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_LESS_THAN_UINT64(SHUTDOWN_LIMIT_MS, nethernet_monotonic_clock_now_ms() - before);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_scan_ends_with_its_runtime);
    RUN_TEST(test_query_ends_with_its_runtime);
    RUN_TEST(test_endpoint_dial_ends_with_its_runtime);
    RUN_TEST(test_dial_that_waits_for_a_relay_ends_with_its_runtime);
    RUN_TEST(test_lan_dial_ends_with_its_runtime);
    RUN_TEST(test_dials_on_several_workers_end_with_the_runtime);

    return UNITY_END();
}
