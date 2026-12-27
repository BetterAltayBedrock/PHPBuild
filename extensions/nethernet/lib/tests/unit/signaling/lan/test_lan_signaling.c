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
 * @file test_lan_signaling.c
 * @brief End-to-end tests of the LAN form: scan, dial, data exchange and refusal.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "nethernet/lan.h"
#include "nethernet/log/logger.h"
#include "core/concurrency/atomic.h"
#include "core/concurrency/thread/thread.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "unity.h"
#include "worker_check.h"

typedef struct side {
    nethernet_atomic_u32 opened;
    nethernet_atomic_u32 closed;
    nethernet_atomic_u32 reason;
    nethernet_atomic_u32 messages;
    nethernet_atomic_pointer session;
} side;

typedef struct scan_result {
    nethernet_atomic_u32 done;
    nethernet_atomic_u32 found;
    uint64_t network_id;
    nethernet_address address;
    char name[64];
    int32_t players;
    bool accepts_self_signed;
} scan_result;

static nethernet_runtime *runtime;
static nethernet_listener *listener;
static uint8_t identity_key[NETHERNET_IDENTITY_KEY_SIZE];
static side host;
static side guest;
static nethernet_atomic_u32 ready;
static nethernet_atomic_u32 listener_closed;
static nethernet_atomic_u32 refuse;
static nethernet_atomic_u32 lan_joins;
static nethernet_atomic_u32 traced_requests;
static nethernet_atomic_u32 traced_offers;
static nethernet_atomic_u32 traced_answers;
static nethernet_atomic_u32 logged_sessions;

static nethernet_log_logger trace_logger;

/* Compares two texts of known size. */
static bool trace_text_is(const nethernet_log_text text, const nethernet_log_text expected)
{
    const size_t size = nethernet_log_text_size(text);

    return size == nethernet_log_text_size(expected) && memcmp(text.data, expected.data, size) == 0;
}

/* Tells whether a record has a field of a name with a text or boolean value. */
static bool trace_field_is(const nethernet_log_entry *record, const nethernet_log_text key,
                           const nethernet_log_text value)
{
    for (size_t index = 0; index < record->field_count; index++) {
        const nethernet_log_field *const field = &record->fields[index];

        if (!trace_text_is(field->key, key)) {
            continue;
        }

        if (field->type == NETHERNET_LOG_FIELD_TYPE_BOOLEAN) {
            return field->value.boolean == trace_text_is(value, NETHERNET_LOG_TEXT_LITERAL("true"));
        }

        return field->type == NETHERNET_LOG_FIELD_TYPE_TEXT && trace_text_is(field->value.text, value);
    }

    return false;
}

static bool trace_message_is(const nethernet_log_entry *record, const nethernet_log_text message)
{
    return trace_text_is(record->message, message);
}

/* Counts the LAN trace records the tests look for; called from the workers. */
static void trace_sink(void *user, const nethernet_log_category *category, const nethernet_log_entry *record)
{
    (void)user;

    if (record->level == NETHERNET_LOG_LEVEL_INFO &&
        trace_message_is(record, NETHERNET_LOG_TEXT_LITERAL("session opened")) &&
        trace_text_is(category->name, NETHERNET_LOG_TEXT_LITERAL("net.session"))) {
        nethernet_atomic_u32_fetch_add(&logged_sessions, 1);
    }

    if (record->level != NETHERNET_LOG_LEVEL_TRACE) {
        return;
    }

    if (trace_message_is(record, NETHERNET_LOG_TEXT_LITERAL("discovery request")) &&
        trace_field_is(record, NETHERNET_LOG_TEXT_LITERAL("answered"), NETHERNET_LOG_TEXT_LITERAL("true"))) {
        nethernet_atomic_u32_fetch_add(&traced_requests, 1);
    }

    if (trace_message_is(record, NETHERNET_LOG_TEXT_LITERAL("message received")) &&
        trace_field_is(record, NETHERNET_LOG_TEXT_LITERAL("signal"), NETHERNET_LOG_TEXT_LITERAL("CONNECTREQUEST"))) {
        nethernet_atomic_u32_fetch_add(&traced_offers, 1);
    }

    if (trace_message_is(record, NETHERNET_LOG_TEXT_LITERAL("signal sent")) &&
        trace_field_is(record, NETHERNET_LOG_TEXT_LITERAL("signal"), NETHERNET_LOG_TEXT_LITERAL("CONNECTRESPONSE"))) {
        nethernet_atomic_u32_fetch_add(&traced_answers, 1);
    }
}

static void on_open(nethernet_session *session, void *user)
{
    side *self = user;
    nethernet_session_retain(session);
    nethernet_atomic_pointer_store(&self->session, session);
    nethernet_atomic_u32_store(&self->opened, 1);

    if (self == &guest) {
        TEST_WORKER_CHECK((NETHERNET_STATUS_OK) ==
                          (nethernet_session_send(session, NETHERNET_CHANNEL_RELIABLE, "over lan", 8)));
    }
}

static void on_message(nethernet_session *session, const nethernet_channel channel, const uint8_t *data,
                       const size_t size, void *user)
{
    side *self = user;
    (void)channel;
    nethernet_atomic_u32_fetch_add(&self->messages, 1);

    if (self == &host && size == 8 && memcmp(data, "over lan", 8) == 0) {
        TEST_WORKER_CHECK((NETHERNET_STATUS_OK) ==
                          (nethernet_session_send(session, NETHERNET_CHANNEL_RELIABLE, "ack", 3)));
    }
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    side *self = user;
    (void)session;
    nethernet_atomic_u32_store(&self->reason, (uint32_t)reason);
    nethernet_atomic_u32_store(&self->closed, 1);
}

static void on_ready(nethernet_listener *ready_listener, const nethernet_status status, void *user)
{
    (void)ready_listener;
    (void)user;
    TEST_WORKER_CHECK((NETHERNET_STATUS_OK) == (status));
    nethernet_atomic_u32_store(&ready, 1);
}

static bool on_join(nethernet_listener *join_listener, const nethernet_join_request *request,
                    nethernet_session_events *out_events, void *user)
{
    (void)join_listener;
    (void)user;

    if (request->form == NETHERNET_SIGNALING_LAN) {
        nethernet_atomic_u32_fetch_add(&lan_joins, 1);
    }

    *out_events = (nethernet_session_events){
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = NULL,
        .on_closed = on_closed,
        .user = &host,
    };

    return nethernet_atomic_u32_load(&refuse) == 0 && !request->player_verified && request->player_claims != NULL;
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

void setUp(void)
{
    test_worker_check_reset();
    listener = NULL;
    runtime = NULL;
    memset(&host, 0, sizeof(host));
    memset(&guest, 0, sizeof(guest));
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.worker_count = 2;
    nethernet_log_logger_init(&trace_logger, NETHERNET_LOG_LEVEL_TRACE, trace_sink, NULL);
    config.logger = &trace_logger;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_generate(identity_key));
    nethernet_atomic_u32_store(&ready, 0);
    nethernet_atomic_u32_store(&listener_closed, 0);
    nethernet_atomic_u32_store(&refuse, 0);
    nethernet_atomic_u32_store(&lan_joins, 0);
    nethernet_atomic_u32_store(&traced_requests, 0);
    nethernet_atomic_u32_store(&traced_offers, 0);
    nethernet_atomic_u32_store(&traced_answers, 0);
    nethernet_atomic_u32_store(&logged_sessions, 0);

    nethernet_listener_config listener_config;
    nethernet_listener_config_init(&listener_config);
    listener_config.session_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    listener_config.serve_endpoint = false;
    listener_config.serve_lan = true;
    listener_config.lan_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    listener_config.network_id = 424242;
    listener_config.download_service_keys = false;
    listener_config.identity_key = identity_key;
    listener_config.announcement = (nethernet_announcement){
        .name = "LAN World",
        .protocol = 924,
        .version = "1.26.60",
        .level = "Level",
        .players = 1,
        .max_players = 8,
        .game_type = 1,
    };
    const nethernet_listener_events events = {
        .on_ready = on_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_listener_create(runtime, &listener_config, &events, &listener));
    TEST_ASSERT_TRUE(wait_flag(&ready));
}

void tearDown(void)
{
    /* A setUp that failed early leaves nothing to close. */
    if (listener != NULL) {
        nethernet_listener_close(listener);
        TEST_ASSERT_TRUE(wait_flag(&listener_closed));
    }

    nethernet_session_release(nethernet_atomic_pointer_load(&host.session));
    nethernet_session_release(nethernet_atomic_pointer_load(&guest.session));

    nethernet_thread_sleep_ms(100);

    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_EQUAL_UINT32(0, test_worker_check_failures());
}

static void on_server(const nethernet_lan_server *server, void *user)
{
    scan_result *result = user;
    result->network_id = server->network_id;
    result->address = server->address;
    (void)snprintf(result->name, sizeof(result->name), "%s", server->announcement.name);
    result->players = server->announcement.players;
    result->accepts_self_signed = server->accepts_self_signed_auth;
    nethernet_atomic_u32_fetch_add(&result->found, 1);
}

static void on_scan_done(const nethernet_status status, void *user)
{
    scan_result *result = user;
    TEST_WORKER_CHECK((NETHERNET_STATUS_OK) == (status));
    nethernet_atomic_u32_store(&result->done, 1);
}

static void scan(scan_result *result)
{
    memset(result, 0, sizeof(*result));
    nethernet_lan_scan_config config;
    nethernet_lan_scan_config_init(&config);
    config.local_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.broadcast_address = nethernet_listener_lan_address(listener);
    config.duration_ms = 600;
    config.interval_ms = 200;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_scan(runtime, &config, on_server, on_scan_done, result));
    TEST_ASSERT_TRUE(wait_flag(&result->done));
}

static void dial(void)
{
    nethernet_lan_dial_config config;
    nethernet_lan_dial_config_init(&config);
    config.server_address = nethernet_listener_lan_address(listener);
    config.server_network_id = nethernet_listener_network_id(listener);
    config.signaling_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.local_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.events = (nethernet_session_events){
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = NULL,
        .on_closed = on_closed,
        .user = &guest,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_dial(runtime, &config));
}

static void test_scan_finds_the_listener_once(void)
{
    static scan_result result;
    scan(&result);
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&result.found));
    TEST_ASSERT_EQUAL_UINT64(424242, result.network_id);
    TEST_ASSERT_EQUAL_STRING("LAN World", result.name);
    TEST_ASSERT_EQUAL_INT32(1, result.players);
    TEST_ASSERT_TRUE(result.accepts_self_signed);
    TEST_ASSERT_EQUAL_UINT16(nethernet_listener_lan_address(listener).port, result.address.port);
    TEST_ASSERT_TRUE(wait_flag(&traced_requests));

    const nethernet_announcement update = {
        .name = "Renamed",
        .protocol = 924,
        .version = "1.26.60",
        .level = "Level",
        .players = 5,
        .max_players = 8,
        .game_type = 1,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_set_announcement(listener, &update));
    scan(&result);
    TEST_ASSERT_EQUAL_STRING("Renamed", result.name);
    TEST_ASSERT_EQUAL_INT32(5, result.players);
}

static void test_dial_exchanges_messages(void)
{
    dial();
    TEST_ASSERT_TRUE(wait_flag(&guest.opened));
    TEST_ASSERT_TRUE(wait_flag(&host.opened));
    TEST_ASSERT_TRUE(wait_flag(&guest.messages));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&lan_joins));
    TEST_ASSERT_TRUE(wait_flag(&traced_offers));
    TEST_ASSERT_TRUE(wait_flag(&logged_sessions));
    TEST_ASSERT_TRUE(wait_flag(&traced_answers));
    const nethernet_session *host_session = nethernet_atomic_pointer_load(&host.session);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNALING_LAN, nethernet_session_form(host_session));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNALING_LAN,
                          nethernet_session_form(nethernet_atomic_pointer_load(&guest.session)));

    nethernet_session_close(nethernet_atomic_pointer_load(&guest.session));
    TEST_ASSERT_TRUE(wait_flag(&host.closed));
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
}

static void test_refused_dial_reports_signaling_failure(void)
{
    nethernet_atomic_u32_store(&refuse, 1);
    dial();
    TEST_ASSERT_TRUE(wait_flag(&guest.closed));
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_CLOSE_SIGNALING_FAILED, nethernet_atomic_u32_load(&guest.reason));
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_atomic_u32_load(&guest.opened));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_scan_finds_the_listener_once);
    RUN_TEST(test_dial_exchanges_messages);
    RUN_TEST(test_refused_dial_reports_signaling_failure);

    return UNITY_END();
}
