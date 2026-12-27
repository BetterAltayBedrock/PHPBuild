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
 * @file test_turn_relay.c
 * @brief End-to-end tests of sessions forced through a TURN relay: a relay-only host, a relay-only dialer, refusals
 * without an allocation and the validation of the settings.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "nethernet/dial.h"
#include "nethernet/listener.h"
#include "api/session/session_control.h"
#include "core/concurrency/atomic.h"
#include "core/concurrency/thread/thread.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "test_certificates.h"
#include "test_turn_server.h"
#include "unity.h"
#include "worker_check.h"

typedef struct side {
    nethernet_atomic_u32 opened;
    nethernet_atomic_u32 closed;
    nethernet_atomic_u32 reason;
    nethernet_atomic_u32 messages;
    nethernet_atomic_u32 candidates;
    nethernet_atomic_u32 relayed_candidates;
    nethernet_atomic_pointer session;
} side;

static nethernet_runtime *runtime;
static nethernet_listener *listener;
static test_turn_server *relay;
static uint8_t identity_key[NETHERNET_IDENTITY_KEY_SIZE];
static side host;
static side guest;
static nethernet_atomic_u32 ready;
static nethernet_atomic_u32 ready_status;
static nethernet_atomic_u32 listener_closed;
static char relay_url[64];
static nethernet_turn_server relay_server;

static void count_candidates(side *self, const nethernet_session *session)
{
    nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
    const size_t count = nethernet_session_local_candidates(session, candidates,
                                                            NETHERNET_SESSION_PORT_CANDIDATE_LIMIT);
    uint32_t relayed = 0;

    for (size_t index = 0; index < count; ++index) {
        relayed += candidates[index].type == NETHERNET_ICE_CANDIDATE_RELAYED ? 1u : 0u;
    }

    nethernet_atomic_u32_store(&self->candidates, (uint32_t)count);
    nethernet_atomic_u32_store(&self->relayed_candidates, relayed);
}

static void on_open(nethernet_session *session, void *user)
{
    side *self = user;
    count_candidates(self, session);
    nethernet_session_retain(session);
    nethernet_atomic_pointer_store(&self->session, session);
    nethernet_atomic_u32_store(&self->opened, 1);

    if (self == &guest) {
        TEST_WORKER_CHECK(nethernet_session_send(session, NETHERNET_CHANNEL_RELIABLE, "relayed", 7) ==
                          NETHERNET_STATUS_OK);
    }
}

static void on_message(nethernet_session *session, const nethernet_channel channel, const uint8_t *data,
                       const size_t size, void *user)
{
    side *self = user;

    /* Counted before the echo: the dialer checks the count as soon as the echo reaches it. */
    nethernet_atomic_u32_fetch_add(&self->messages, 1);

    if (self == &host) {
        TEST_WORKER_CHECK(nethernet_session_send(session, channel, data, size) == NETHERNET_STATUS_OK);
    }
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    (void)session;
    side *self = user;
    nethernet_atomic_u32_store(&self->reason, (uint32_t)reason);
    nethernet_atomic_u32_store(&self->closed, 1);
}

static void on_ready(nethernet_listener *ready_listener, const nethernet_status status, void *user)
{
    (void)ready_listener;
    (void)user;
    nethernet_atomic_u32_store(&ready_status, (uint32_t)status);
    nethernet_atomic_u32_store(&ready, 1);
}

static bool on_join(nethernet_listener *join_listener, const nethernet_join_request *request,
                    nethernet_session_events *out_events, void *user)
{
    (void)join_listener;
    (void)request;
    (void)user;
    *out_events = (nethernet_session_events){
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = NULL,
        .on_closed = on_closed,
        .user = &host,
    };

    return true;
}

static void on_listener_closed(nethernet_listener *closed_listener, void *user)
{
    (void)closed_listener;
    (void)user;
    nethernet_atomic_u32_store(&listener_closed, 1);
}

static bool wait_flag(const nethernet_atomic_u32 *flag)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 20000;

    while (nethernet_atomic_u32_load(flag) == 0 && nethernet_monotonic_clock_now_ms() < deadline) {
        nethernet_thread_sleep_ms(1);
    }

    return nethernet_atomic_u32_load(flag) != 0;
}

static void wait_allocations(const uint32_t count)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;

    while (test_turn_server_allocations(relay) < count && nethernet_monotonic_clock_now_ms() < deadline) {
        nethernet_thread_sleep_ms(1);
    }

    TEST_ASSERT_TRUE(test_turn_server_allocations(relay) >= count);

    /* The double counts a grant when it sends it; the ports take it a moment later on their workers. */
    nethernet_thread_sleep_ms(300);
}

static void listener_defaults(nethernet_listener_config *config)
{
    nethernet_listener_config_init(config);
    config->session_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config->endpoint_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config->identity_key = identity_key;
    config->identity_domain = "relay.test";
    config->download_service_keys = false;
    config->announcement = (nethernet_announcement){
        .name = "Relay",
        .protocol = 924,
        .version = "1.26.60",
        .level = "Level",
        .players = 0,
        .max_players = 10,
        .game_type = 0,
    };
}

static void start_listener(const nethernet_listener_config *config)
{
    const nethernet_listener_events events = {
        .on_ready = on_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_create(runtime, config, &events, &listener));
    TEST_ASSERT_TRUE(wait_flag(&ready));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, (int)nethernet_atomic_u32_load(&ready_status));
}

static void dial_defaults(nethernet_endpoint_dial_config *config)
{
    nethernet_endpoint_dial_config_init(config);
    config->server_address = nethernet_listener_endpoint_address(listener);
    config->host = "localhost";
    config->local_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config->events = (nethernet_session_events){
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = NULL,
        .on_closed = on_closed,
        .user = &guest,
    };
}

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.worker_count = 2;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_generate(identity_key));
    memset(&host, 0, sizeof(host));
    memset(&guest, 0, sizeof(guest));
    nethernet_atomic_u32_store(&ready, 0);
    test_worker_check_reset();
    nethernet_atomic_u32_store(&listener_closed, 0);
    listener = NULL;
    relay = test_turn_server_start();
    TEST_ASSERT_NOT_NULL(relay);
    snprintf(relay_url, sizeof(relay_url), "turn:127.0.0.1:%u?transport=udp", test_turn_server_port(relay));
    relay_server =
        (nethernet_turn_server){.url = relay_url, .username = TEST_TURN_USERNAME, .password = TEST_TURN_PASSWORD};
}

void tearDown(void)
{
    if (listener != NULL && nethernet_atomic_u32_load(&listener_closed) == 0) {
        nethernet_listener_close(listener);
        TEST_ASSERT_TRUE(wait_flag(&listener_closed));
    }

    nethernet_session_release(nethernet_atomic_pointer_load(&host.session));
    nethernet_session_release(nethernet_atomic_pointer_load(&guest.session));

    nethernet_thread_sleep_ms(200);

    nethernet_runtime_destroy(runtime);
    test_turn_server_stop(relay);
    TEST_ASSERT_EQUAL_UINT32(0, test_worker_check_failures());
}

static void exchange_and_close(void)
{
    TEST_ASSERT_TRUE(wait_flag(&guest.opened));
    TEST_ASSERT_TRUE(wait_flag(&host.opened));
    TEST_ASSERT_TRUE(wait_flag(&guest.messages));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&host.messages));
    TEST_ASSERT_EQUAL_UINT32(0, test_worker_check_failures());
    nethernet_session_close(nethernet_atomic_pointer_load(&guest.session));
    TEST_ASSERT_TRUE(wait_flag(&host.closed));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
}

static void test_relay_only_host_hides_its_addresses(void)
{
    nethernet_listener_config config;
    listener_defaults(&config);
    config.turn_servers = &relay_server;
    config.turn_server_count = 1;
    config.relay_only = true;
    start_listener(&config);
    wait_allocations(2);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    exchange_and_close();
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&host.candidates));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&host.relayed_candidates));
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_atomic_u32_load(&guest.relayed_candidates));
    TEST_ASSERT_TRUE(test_turn_server_relayed_out(relay) > 0);
    TEST_ASSERT_TRUE(test_turn_server_relayed_in(relay) > 0);

    /* The ports release their allocations once the listener and the last session let go of them. */
    nethernet_session_release(nethernet_atomic_pointer_load(&host.session));
    nethernet_session_release(nethernet_atomic_pointer_load(&guest.session));
    nethernet_atomic_pointer_store(&host.session, NULL);
    nethernet_atomic_pointer_store(&guest.session, NULL);
    nethernet_listener_close(listener);
    TEST_ASSERT_TRUE(wait_flag(&listener_closed));
    uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;

    while (test_turn_server_releases(relay) < 2 && nethernet_monotonic_clock_now_ms() < deadline) {
        nethernet_thread_sleep_ms(1);
    }

    TEST_ASSERT_EQUAL_UINT32(2, test_turn_server_releases(relay));
}

static void test_relay_only_dialer(void)
{
    nethernet_listener_config config;
    listener_defaults(&config);
    start_listener(&config);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    dial.turn_servers = &relay_server;
    dial.turn_server_count = 1;
    dial.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    exchange_and_close();
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&guest.candidates));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&guest.relayed_candidates));
    TEST_ASSERT_TRUE(test_turn_server_relayed_out(relay) > 0);
}

static void dial_through(const nethernet_turn_server *server)
{
    nethernet_listener_config config;
    listener_defaults(&config);
    start_listener(&config);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    dial.turn_servers = server;
    dial.turn_server_count = 1;
    dial.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    exchange_and_close();
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&guest.candidates));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&guest.relayed_candidates));
    TEST_ASSERT_TRUE(test_turn_server_relayed_out(relay) > 0);
    TEST_ASSERT_TRUE(test_turn_server_relayed_in(relay) > 0);
}

static void test_relay_over_tcp(void)
{
    char url[64];
    snprintf(url, sizeof(url), "turn:127.0.0.1:%u?transport=tcp", test_turn_server_tcp_port(relay));
    const nethernet_turn_server server = {.url = url, .username = TEST_TURN_USERNAME, .password = TEST_TURN_PASSWORD};
    dial_through(&server);
    TEST_ASSERT_EQUAL_UINT32(1, test_turn_server_stream_clients(relay));
}

static void test_relay_over_tls(void)
{
    char url[64];
    snprintf(url, sizeof(url), "turns:127.0.0.1:%u", test_turn_server_tls_port(relay));
    const nethernet_turn_server server = {
        .url = url,
        .username = TEST_TURN_USERNAME,
        .password = TEST_TURN_PASSWORD,
        .trust_anchors_pem = test_authority_pem,
    };
    dial_through(&server);
    TEST_ASSERT_EQUAL_UINT32(1, test_turn_server_stream_clients(relay));
}

static void test_relay_over_dtls(void)
{
    char url[64];
    snprintf(url, sizeof(url), "turns:localhost:%u?transport=udp", test_turn_server_port(relay));
    const nethernet_turn_server server = {
        .url = url,
        .username = TEST_TURN_USERNAME,
        .password = TEST_TURN_PASSWORD,
        .trust_anchors_pem = test_authority_pem,
    };
    dial_through(&server);
    TEST_ASSERT_TRUE(test_turn_server_dtls_clients(relay) >= 1);
    TEST_ASSERT_EQUAL_UINT32(0, test_turn_server_stream_clients(relay));
}

static void test_relay_host_over_tls(void)
{
    char url[64];
    snprintf(url, sizeof(url), "turns:localhost:%u?transport=tcp", test_turn_server_tls_port(relay));
    const nethernet_turn_server server = {
        .url = url,
        .username = TEST_TURN_USERNAME,
        .password = TEST_TURN_PASSWORD,
        .trust_anchors_pem = test_authority_pem,
    };
    nethernet_listener_config config;
    listener_defaults(&config);
    config.turn_servers = &server;
    config.turn_server_count = 1;
    config.relay_only = true;
    start_listener(&config);
    wait_allocations(2);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    exchange_and_close();
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&host.relayed_candidates));
    TEST_ASSERT_EQUAL_UINT32(2, test_turn_server_stream_clients(relay));
}

/* The certificate of the double is not signed by an authority the system trusts. */
static void test_relay_over_tls_without_trust_is_refused(void)
{
    char url[64];
    snprintf(url, sizeof(url), "turns:127.0.0.1:%u", test_turn_server_tls_port(relay));
    const nethernet_turn_server server = {.url = url, .username = TEST_TURN_USERNAME, .password = TEST_TURN_PASSWORD};
    nethernet_listener_config config;
    listener_defaults(&config);
    start_listener(&config);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    dial.turn_servers = &server;
    dial.turn_server_count = 1;
    dial.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_UNREACHABLE, nethernet_atomic_u32_load(&guest.reason));
    TEST_ASSERT_EQUAL_UINT32(0, test_turn_server_allocations(relay));
}

static void test_relay_over_dtls_without_trust_is_refused(void)
{
    char url[64];
    snprintf(url, sizeof(url), "turns:127.0.0.1:%u?transport=udp", test_turn_server_port(relay));
    const nethernet_turn_server server = {.url = url, .username = TEST_TURN_USERNAME, .password = TEST_TURN_PASSWORD};
    nethernet_listener_config config;
    listener_defaults(&config);
    start_listener(&config);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    dial.turn_servers = &server;
    dial.turn_server_count = 1;
    dial.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_UNREACHABLE, nethernet_atomic_u32_load(&guest.reason));
    TEST_ASSERT_EQUAL_UINT32(0, test_turn_server_allocations(relay));
}

/* A server that refuses connections gives way to the next one without waiting. */
static void test_relay_moves_to_the_next_server(void)
{
    char dead[64];
    char url[64];
    snprintf(dead, sizeof(dead), "turn:127.0.0.1:%u?transport=tcp", test_turn_server_port(relay));
    snprintf(url, sizeof(url), "turn:127.0.0.1:%u?transport=tcp", test_turn_server_tcp_port(relay));
    const nethernet_turn_server servers[] = {
        {.url = dead, .username = TEST_TURN_USERNAME, .password = TEST_TURN_PASSWORD},
        {.url = url, .username = TEST_TURN_USERNAME, .password = TEST_TURN_PASSWORD},
    };
    nethernet_listener_config config;
    listener_defaults(&config);
    start_listener(&config);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    dial.turn_servers = servers;
    dial.turn_server_count = 2;
    dial.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    exchange_and_close();
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&guest.relayed_candidates));
}

/* The runtime goes away while both ends are open and the dialer still holds its allocation. */
static void test_runtime_is_destroyed_with_relayed_sessions_open(void)
{
    nethernet_listener_config config;
    listener_defaults(&config);
    start_listener(&config);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    dial.turn_servers = &relay_server;
    dial.turn_server_count = 1;
    dial.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    TEST_ASSERT_TRUE(wait_flag(&guest.opened));
    TEST_ASSERT_TRUE(wait_flag(&host.opened));
}

static void test_relay_only_without_allocation_is_refused(void)
{
    static nethernet_turn_server wrong;
    wrong = (nethernet_turn_server){.url = relay_url, .username = TEST_TURN_USERNAME, .password = "wrong-password"};
    nethernet_listener_config config;
    listener_defaults(&config);
    config.turn_servers = &wrong;
    config.turn_server_count = 1;
    config.relay_only = true;
    start_listener(&config);

    nethernet_endpoint_dial_config dial;
    dial_defaults(&dial);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_SIGNALING_FAILED, nethernet_atomic_u32_load(&guest.reason));
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_atomic_u32_load(&host.opened));
    TEST_ASSERT_EQUAL_UINT32(0, test_turn_server_allocations(relay));

    memset(&guest, 0, sizeof(guest));
    dial_defaults(&dial);
    dial.turn_servers = &wrong;
    dial.turn_server_count = 1;
    dial.relay_only = true;
    dial.signaling_timeout_ms = 1500;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &dial));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_UNREACHABLE, nethernet_atomic_u32_load(&guest.reason));
}

static void test_settings_are_validated(void)
{
    static const nethernet_turn_server stun = {.url = "stun:127.0.0.1:3478", .username = "a", .password = "b"};
    static const nethernet_turn_server tls = {
        .url = "turns:127.0.0.1:5349?transport=sctp",
        .username = "a",
        .password = "b",
    };
    nethernet_listener_events events = {
        .on_ready = on_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };
    nethernet_listener *refused = NULL;
    nethernet_listener_config config;
    listener_defaults(&config);
    config.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_listener_create(runtime, &config, &events, &refused));
    config.turn_servers = &stun;
    config.turn_server_count = 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_listener_create(runtime, &config, &events, &refused));
    config.turn_servers = &tls;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_listener_create(runtime, &config, &events, &refused));
    config.turn_server_count = NETHERNET_TURN_SERVER_LIMIT + 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_listener_create(runtime, &config, &events, &refused));
    TEST_ASSERT_NULL(refused);

    nethernet_endpoint_dial_config dial;
    nethernet_endpoint_dial_config_init(&dial);
    dial.host = "localhost";
    dial.relay_only = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_endpoint_dial(runtime, &dial));
    dial.turn_servers = &stun;
    dial.turn_server_count = 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_endpoint_dial(runtime, &dial));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_relay_only_host_hides_its_addresses);
    RUN_TEST(test_relay_only_dialer);
    RUN_TEST(test_relay_over_tcp);
    RUN_TEST(test_relay_over_tls);
    RUN_TEST(test_relay_over_dtls);
    RUN_TEST(test_relay_host_over_tls);
    RUN_TEST(test_relay_over_tls_without_trust_is_refused);
    RUN_TEST(test_relay_over_dtls_without_trust_is_refused);
    RUN_TEST(test_relay_moves_to_the_next_server);
    RUN_TEST(test_runtime_is_destroyed_with_relayed_sessions_open);
    RUN_TEST(test_relay_only_without_allocation_is_refused);
    RUN_TEST(test_settings_are_validated);

    return UNITY_END();
}
