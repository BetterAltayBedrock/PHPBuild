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
 * @file test_endpoint_signaling.c
 * @brief End-to-end tests of endpoint signaling: a listener and dialers on a threaded runtime over loopback.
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
#include "test_stun_server.h"
#include "unity.h"
#include "worker_check.h"

typedef struct side {
    nethernet_atomic_u32 opened;
    nethernet_atomic_u32 closed;
    nethernet_atomic_u32 reason;
    nethernet_atomic_u32 messages;
    nethernet_atomic_pointer session;
} side;

static nethernet_runtime *runtime;
static nethernet_listener *listener;
static uint8_t identity_key[NETHERNET_IDENTITY_KEY_SIZE];
static side host;
static side guest;
static nethernet_atomic_u32 ready;
static nethernet_atomic_u32 ready_status;
static nethernet_atomic_u32 listener_closed;
static nethernet_atomic_u32 joins;
static nethernet_atomic_u32 trust_answer;
static uint8_t seen_thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE];
static nethernet_atomic_u32 host_reflexive;
static const char *stun_url;

static void count_host_reflexive(const nethernet_session *session)
{
    nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
    const size_t count = nethernet_session_local_candidates(session, candidates,
                                                            NETHERNET_SESSION_PORT_CANDIDATE_LIMIT);

    for (size_t index = 0; index < count; ++index) {
        if (candidates[index].type == NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE &&
            candidates[index].address.port == test_stun_public_address.port &&
            memcmp(candidates[index].address.ip, test_stun_public_address.ip, 4) == 0) {
            nethernet_atomic_u32_fetch_add(&host_reflexive, 1);
        }
    }
}

static void on_open(nethernet_session *session, void *user)
{
    side *self = user;

    if (self == &host) {
        count_host_reflexive(session);
    }

    nethernet_atomic_pointer_store(&self->session, session);
    nethernet_session_retain(session);
    nethernet_atomic_u32_store(&self->opened, 1);

    if (self == &guest) {
        TEST_WORKER_CHECK((NETHERNET_STATUS_OK) ==
                          (nethernet_session_send(session, NETHERNET_CHANNEL_RELIABLE, "hello host", 10)));
    }
}

static void on_message(nethernet_session *session, const nethernet_channel channel, const uint8_t *data,
                       const size_t size, void *user)
{
    side *self = user;
    (void)channel;
    nethernet_atomic_u32_fetch_add(&self->messages, 1);

    if (self == &host && size == 10 && memcmp(data, "hello host", 10) == 0) {
        TEST_WORKER_CHECK((NETHERNET_STATUS_OK) ==
                          (nethernet_session_send(session, NETHERNET_CHANNEL_UNRELIABLE, "hi", 2)));
    }
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    side *self = user;
    (void)session;
    nethernet_atomic_u32_store(&self->reason, (uint32_t)reason);
    nethernet_atomic_u32_store(&self->closed, 1);
}

static const nethernet_session_events host_events = {
    .on_open = on_open,
    .on_message = on_message,
    .on_writable = NULL,
    .on_closed = on_closed,
    .user = &host,
};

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
    (void)user;
    nethernet_atomic_u32_fetch_add(&joins, 1);

    if (strcmp(request->network_id, "refused") == 0) {
        return false;
    }

    *out_events = host_events;

    return !request->player_verified;
}

static void on_listener_closed(nethernet_listener *closed_listener, void *user)
{
    (void)closed_listener;
    (void)user;
    nethernet_atomic_u32_store(&listener_closed, 1);
}

static bool trust(const uint8_t thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE], const char *domain, void *user)
{
    (void)domain;
    (void)user;
    memcpy(seen_thumbprint, thumbprint, NETHERNET_IDENTITY_THUMBPRINT_SIZE);

    return nethernet_atomic_u32_load(&trust_answer) != 0;
}

static bool wait_flag(const nethernet_atomic_u32 *flag)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 20000;

    while (nethernet_atomic_u32_load(flag) == 0 && nethernet_monotonic_clock_now_ms() < deadline) {
        nethernet_thread_sleep_ms(1);
    }

    return nethernet_atomic_u32_load(flag) != 0;
}

static void start_listener(const bool https)
{
    nethernet_listener_config config;
    nethernet_listener_config_init(&config);
    config.session_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.endpoint_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.identity_key = identity_key;
    config.identity_domain = "test.example";
    config.download_service_keys = false;
    config.announcement = (nethernet_announcement){
        .name = "Dedicated Server",
        .protocol = 2177,
        .version = "1.26.50",
        .level = "Bedrock level",
        .players = 3,
        .max_players = 20,
        .game_type = 0,
    };

    if (stun_url != NULL) {
        config.stun_servers = &stun_url;
        config.stun_server_count = 1;
    }

    if (https) {
        config.tls_certificate_pem = test_server_certificate_pem;
        config.tls_private_key_pem = test_server_key_pem;
    }

    const nethernet_listener_events events = {
        .on_ready = on_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_create(runtime, &config, &events, &listener));
    TEST_ASSERT_TRUE(wait_flag(&ready));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, (int)nethernet_atomic_u32_load(&ready_status));
}

void setUp(void)
{
    test_worker_check_reset();
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.worker_count = 2;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_generate(identity_key));
    memset(&host, 0, sizeof(host));
    memset(&guest, 0, sizeof(guest));
    nethernet_atomic_u32_store(&ready, 0);
    nethernet_atomic_u32_store(&listener_closed, 0);
    nethernet_atomic_u32_store(&joins, 0);
    nethernet_atomic_u32_store(&trust_answer, 1);
    nethernet_atomic_u32_store(&host_reflexive, 0);
    stun_url = NULL;
}

void tearDown(void)
{
    if (nethernet_atomic_u32_load(&listener_closed) == 0) {
        nethernet_listener_close(listener);
        TEST_ASSERT_TRUE(wait_flag(&listener_closed));
    }

    nethernet_session_release(nethernet_atomic_pointer_load(&host.session));
    nethernet_session_release(nethernet_atomic_pointer_load(&guest.session));

    nethernet_thread_sleep_ms(100);

    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_EQUAL_UINT32(0, test_worker_check_failures());
}

static void dial(const char *network_id, const bool https)
{
    nethernet_endpoint_dial_config config;
    nethernet_endpoint_dial_config_init(&config);
    config.server_address = nethernet_listener_endpoint_address(listener);
    config.host = "localhost";
    config.https = https;
    config.tls_anchors_pem = https ? test_authority_pem : NULL;
    config.network_id = network_id;
    config.local_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.events = (nethernet_session_events){
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = NULL,
        .on_closed = on_closed,
        .user = &guest,
    };
    config.trust_host = trust;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &config));
}

typedef struct query_result {
    nethernet_atomic_u32 done;
    nethernet_status status;
    char name[64];
    int32_t protocol;
    int32_t max_players;
} query_result;

static void on_announcement(const nethernet_status status, const nethernet_announcement *announcement, void *user)
{
    query_result *result = user;
    result->status = status;

    if (announcement != NULL) {
        (void)snprintf(result->name, sizeof(result->name), "%s", announcement->name);
        result->protocol = announcement->protocol;
        result->max_players = announcement->max_players;
    }

    nethernet_atomic_u32_store(&result->done, 1);
}

static void test_query_dial_exchange_and_close_over_http(void)
{
    start_listener(false);
    const nethernet_address endpoint = nethernet_listener_endpoint_address(listener);
    static query_result query;
    query = (query_result){0};
    nethernet_endpoint_query_config where;
    nethernet_endpoint_query_config_init(&where);
    TEST_ASSERT_FALSE(where.https);
    TEST_ASSERT_EQUAL_UINT32(10000, where.timeout_ms);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_endpoint_query(runtime, &where, on_announcement, &query));
    where.server_address = endpoint;
    where.host = "localhost";
    where.timeout_ms = 5000;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_endpoint_query(runtime, &where, NULL, &query));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_endpoint_query(runtime, NULL, on_announcement, &query));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_query(runtime, &where, on_announcement, &query));
    TEST_ASSERT_TRUE(wait_flag(&query.done));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, query.status);
    TEST_ASSERT_EQUAL_STRING("Dedicated Server", query.name);
    TEST_ASSERT_EQUAL_INT32(2177, query.protocol);
    TEST_ASSERT_EQUAL_INT32(20, query.max_players);

    dial("12345", false);
    TEST_ASSERT_TRUE(wait_flag(&guest.opened));
    TEST_ASSERT_TRUE(wait_flag(&host.opened));
    TEST_ASSERT_TRUE(wait_flag(&guest.messages));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&host.messages));
    const nethernet_session *host_session = nethernet_atomic_pointer_load(&host.session);
    TEST_ASSERT_EQUAL_STRING("12345", nethernet_session_network_id(host_session));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNALING_ENDPOINT, nethernet_session_form(host_session));

    uint8_t expected[NETHERNET_IDENTITY_THUMBPRINT_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_thumbprint(identity_key, expected));
    TEST_ASSERT_EQUAL_MEMORY(expected, seen_thumbprint, sizeof(expected));

    nethernet_session_close(nethernet_atomic_pointer_load(&guest.session));
    TEST_ASSERT_TRUE(wait_flag(&host.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_REMOTE, nethernet_atomic_u32_load(&host.reason));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_LOCAL, nethernet_atomic_u32_load(&guest.reason));
}

static void test_rejected_host_key_and_refused_join(void)
{
    start_listener(false);
    nethernet_atomic_u32_store(&trust_answer, 0);
    dial("abc", false);
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_IDENTITY_REJECTED, nethernet_atomic_u32_load(&guest.reason));

    memset(&guest, 0, sizeof(guest));
    nethernet_atomic_u32_store(&trust_answer, 1);
    dial("refused", false);
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_SIGNALING_FAILED, nethernet_atomic_u32_load(&guest.reason));
    TEST_ASSERT_EQUAL_UINT32(2, nethernet_atomic_u32_load(&joins));
}

static void test_https_and_shutdown_of_open_sessions(void)
{
    start_listener(true);
    nethernet_atomic_u32_store(&trust_answer, 0);
    dial("tls-guest", true);
    TEST_ASSERT_TRUE(wait_flag(&guest.opened));
    TEST_ASSERT_TRUE(wait_flag(&host.opened));
    nethernet_listener_close(listener);
    TEST_ASSERT_TRUE(wait_flag(&host.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_RUNTIME_SHUTDOWN, nethernet_atomic_u32_load(&host.reason));
    TEST_ASSERT_TRUE(wait_flag(&listener_closed));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
}

static void test_configured_stun_server_adds_the_public_address(void)
{
    test_stun_server *server = test_stun_server_start();
    TEST_ASSERT_NOT_NULL(server);
    char url[64];
    snprintf(url, sizeof(url), "stun:127.0.0.1:%u", test_stun_server_port(server));
    stun_url = url;
    start_listener(false);

    for (const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         test_stun_server_requests(server) < 2 && nethernet_monotonic_clock_now_ms() < deadline;) {
        nethernet_thread_sleep_ms(1);
    }

    TEST_ASSERT_EQUAL_UINT32(2, test_stun_server_requests(server));

    nethernet_thread_sleep_ms(100);

    dial("public", false);
    TEST_ASSERT_TRUE(wait_flag(&guest.opened));
    TEST_ASSERT_TRUE(wait_flag(&host.opened));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&host_reflexive));
    nethernet_listener_close(listener);
    TEST_ASSERT_TRUE(wait_flag(&listener_closed));
    test_stun_server_stop(server);
}

static void test_malformed_stun_server_is_refused(void)
{
    static const char *const urls[] = {"stun:", "turns:relay.example.net"};
    nethernet_listener_config config;
    nethernet_listener_config_init(&config);
    config.identity_key = identity_key;
    config.endpoint_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.stun_servers = urls;

    for (size_t index = 0; index < 2; ++index) {
        config.stun_server_count = 1;
        config.stun_servers = &urls[index];
        nethernet_listener_events events = {
            .on_ready = on_ready,
            .on_join = on_join,
            .on_closed = on_listener_closed,
            .user = NULL,
        };
        nethernet_listener *refused = NULL;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                              nethernet_listener_create(runtime, &config, &events, &refused));
        TEST_ASSERT_NULL(refused);
    }

    config.stun_servers = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_listener_create(runtime, &config, NULL, NULL));
    nethernet_atomic_u32_store(&listener_closed, 1);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_query_dial_exchange_and_close_over_http);
    RUN_TEST(test_rejected_host_key_and_refused_join);
    RUN_TEST(test_https_and_shutdown_of_open_sessions);
    RUN_TEST(test_configured_stun_server_adds_the_public_address);
    RUN_TEST(test_malformed_stun_server_is_refused);

    return UNITY_END();
}
