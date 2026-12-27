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
 * @file test_listener_conversation.c
 * @brief Tests of the LAN and Xbox negotiations of a listener: who may signal a session, and answers after closing.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/runtime.h"
#include "api/listener/listener_record.h"
#include "api/session/session_control.h"
#include "platform/runtime/runtime_access.h"
#include "unity.h"

#define TEST_PEER          "424242"
#define TEST_CONNECTION_ID 7u

static nethernet_runtime *runtime;
static nethernet_listener listener;
static nethernet_listener_slot slot;
static nethernet_session_port *port;
static nethernet_session_credentials *credentials;
static nethernet_session *session;

static nethernet_address player_address(const uint8_t last, const uint16_t port_number)
{
    return (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = port_number, .ip = {192, 0, 2, last}};
}

static void poll_rounds(void)
{
    for (int round = 0; round < 5; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 1));
    }
}

static void signal_error_from(const nethernet_address source)
{
    const nethernet_negotiation_signal signal = {
        .kind = NETHERNET_NEGOTIATION_CONNECT_ERROR,
        .connection_id = TEST_CONNECTION_ID,
        .data = "1",
        .data_size = 1,
    };
    nethernet_listener_conversation_forward(&listener, TEST_PEER, &source, &signal);
    poll_rounds();
}

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    nethernet_worker *worker = nethernet_runtime_worker_at(runtime, 0);
    memset(&listener, 0, sizeof(listener));
    memset(&slot, 0, sizeof(slot));
    slot.worker = worker;
    listener.allocator = nethernet_runtime_allocator(runtime);
    listener.slots = &slot;
    listener.slot_count = 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_conversations_open(&listener, worker));

    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_session_credentials_create(listener.allocator, &credentials));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_port_open(worker, listener.allocator, &loopback, NULL, 0, &port));
    const nethernet_session_setup setup = {
        .port = port,
        .credentials = credentials,
        .offerer = false,
        .form = NETHERNET_SIGNALING_LAN,
        .network_id = TEST_PEER,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_session_create(&setup, &session));
    nethernet_session_retain(session);
}

void tearDown(void)
{
    nethernet_listener_conversations_close(&listener);

    if (!nethernet_session_is_closed(session)) {
        nethernet_session_fail(session, NETHERNET_CLOSE_LOCAL);
    }

    poll_rounds();
    nethernet_session_release(session);
    nethernet_session_port_release(port);
    nethernet_session_credentials_release(credentials);
    poll_rounds();
    nethernet_runtime_destroy(runtime);
}

static void test_only_the_address_of_the_offer_may_end_a_session(void)
{
    const nethernet_address player = player_address(1, 7551);
    nethernet_listener_conversation_begin(&listener, TEST_PEER, &player, TEST_CONNECTION_ID);
    nethernet_listener_conversation_add(&listener, TEST_PEER, &player, TEST_CONNECTION_ID, session);

    signal_error_from(player_address(2, 7551));
    TEST_ASSERT_FALSE(nethernet_session_is_closed(session));

    /* The player may answer from another port. */
    signal_error_from(player_address(1, 50000));
    TEST_ASSERT_TRUE(nethernet_session_is_closed(session));
}

static void test_a_stranger_cannot_cancel_a_session_being_created(void)
{
    const nethernet_address player = player_address(1, 7551);
    nethernet_listener_conversation_begin(&listener, TEST_PEER, &player, TEST_CONNECTION_ID);
    signal_error_from(player_address(2, 7551));
    nethernet_listener_conversation_add(&listener, TEST_PEER, &player, TEST_CONNECTION_ID, session);
    poll_rounds();
    TEST_ASSERT_FALSE(nethernet_session_is_closed(session));
}

static void test_a_form_without_addresses_is_matched_by_its_identifiers(void)
{
    const nethernet_address none = {.family = NETHERNET_ADDRESS_UNSPECIFIED};
    nethernet_listener_conversation_begin(&listener, TEST_PEER, &none, TEST_CONNECTION_ID);
    nethernet_listener_conversation_add(&listener, TEST_PEER, &none, TEST_CONNECTION_ID, session);

    signal_error_from(player_address(1, 7551));
    TEST_ASSERT_FALSE(nethernet_session_is_closed(session));
    signal_error_from(none);
    TEST_ASSERT_TRUE(nethernet_session_is_closed(session));
}

/* The session runs on its own worker, which closes it; the signaling worker must not touch it. */
static void test_an_answer_after_closing_leaves_the_session_to_its_worker(void)
{
    const nethernet_listener_reply reply = {.connection_id = TEST_CONNECTION_ID, .peer = TEST_PEER};
    nethernet_listener_lan_answer(&listener, &reply, session, "v=0", 3, "", 0);
    TEST_ASSERT_FALSE(nethernet_session_is_closed(session));
    nethernet_listener_xbox_answer(&listener, &reply, session, "v=0", 3, "", 0);
    TEST_ASSERT_FALSE(nethernet_session_is_closed(session));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_only_the_address_of_the_offer_may_end_a_session);
    RUN_TEST(test_a_stranger_cannot_cancel_a_session_being_created);
    RUN_TEST(test_a_form_without_addresses_is_matched_by_its_identifiers);
    RUN_TEST(test_an_answer_after_closing_leaves_the_session_to_its_worker);

    return UNITY_END();
}
