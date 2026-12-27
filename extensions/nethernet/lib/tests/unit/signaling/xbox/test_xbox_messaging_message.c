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
 * @file test_xbox_messaging_message.c
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

/**
 * @brief Tests of the JSON-RPC messages of the player messaging service and of the messaging ID of a service token.
 */

#include <stdio.h>
#include <string.h>

#include "core/encoding/base64.h"
#include "signaling/xbox/account/xbox_service_documents.h"
#include "signaling/xbox/service/xbox_messaging_message.h"
#include "signaling/xbox/service/xbox_signaling_message.h"
#include "unity.h"

#define PLAYER  "8f2b4f0e-6f3a-4c55-9d0e-3f1c2b7a9e10"
#define MESSAGE "1c9d5a52-0f6e-4f43-8a3b-5d2e7c4b6a90"

/* Reads a frame from a literal. */
#define READ_FRAME(text, frame) nethernet_messaging_frame_read((text), sizeof(text) - 1, (frame))

static nethernet_messaging_frame frame;
static nethernet_messaging_envelope envelope;
static char buffer[4096];

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_calls_are_written_as_the_game_writes_them(void)
{
    char out[512];
    char inner[256];
    size_t size = nethernet_messaging_call_write(7, NETHERNET_MESSAGING_METHOD_PING, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"System_Ping_v1_0\",\"params\":{}}", out);
    TEST_ASSERT_EQUAL_size_t(strlen(out), size);

    const char *signal = "CANDIDATEADD 9 a \"b\"";
    const size_t inner_size = nethernet_messaging_signal_write("777", signal, strlen(signal), inner, sizeof(inner));
    TEST_ASSERT_EQUAL_STRING("{\"params\":{\"netherNetId\":\"777\",\"message\":\"CANDIDATEADD 9 a \\\"b\\\"\"},"
                             "\"jsonrpc\":\"2.0\",\"method\":\"Signaling_WebRtc_v1_0\"}",
                             inner);

    size = nethernet_messaging_send_write(8, PLAYER, MESSAGE, inner, inner_size, out, sizeof(out));
    TEST_ASSERT_TRUE(size > 0);
    TEST_ASSERT_NOT_NULL(strstr(out, "\"id\":8,\"method\":\"Signaling_SendClientMessage_v1_0\",\"params\":{"
                                     "\"toPlayerId\":\"" PLAYER "\",\"messageId\":\"" MESSAGE "\",\"message\":\"{"
                                     "\\\"params\\\":{\\\"netherNetId\\\":\\\"777\\\""));
    TEST_ASSERT_NOT_NULL(strstr(out, "a \\\\\\\"b\\\\\\\""));

    TEST_ASSERT_TRUE(nethernet_messaging_delivery_write(MESSAGE, inner, sizeof(inner)) > 0);
    TEST_ASSERT_EQUAL_STRING("{\"params\":{\"messageId\":\"" MESSAGE "\"},\"jsonrpc\":\"2.0\","
                             "\"method\":\"Signaling_DeliveryNotification_V1_0\"}",
                             inner);
}

static void test_small_destinations_are_reported(void)
{
    char out[16];
    TEST_ASSERT_EQUAL_size_t(0,
                             nethernet_messaging_call_write(1, NETHERNET_MESSAGING_METHOD_TURN_AUTH, out, sizeof(out)));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_messaging_send_write(1, PLAYER, MESSAGE, "{}", 2, out, sizeof(out)));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_messaging_signal_write("1", "x", 1, out, sizeof(out)));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_messaging_delivery_write(MESSAGE, out, sizeof(out)));
}

static void test_replies_echo_the_identifier(void)
{
    char out[256];
    nethernet_messaging_request_id id = {.present = true, .textual = false, .number = 41, .text = {0}};
    TEST_ASSERT_TRUE(nethernet_messaging_reply_write(&id, true, out, sizeof(out)) > 0);
    TEST_ASSERT_EQUAL_STRING("{\"jsonrpc\":\"2.0\",\"id\":41,\"result\":null}", out);

    id.textual = true;
    memcpy(id.text, "abc", 4);
    TEST_ASSERT_TRUE(nethernet_messaging_reply_write(&id, false, out, sizeof(out)) > 0);
    TEST_ASSERT_EQUAL_STRING("{\"jsonrpc\":\"2.0\",\"id\":\"abc\",\"error\":{\"code\":-32601,"
                             "\"message\":\"Method not found\"}}",
                             out);
}

static void test_answers_carry_results_and_errors(void)
{
    nethernet_ice_servers servers;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          READ_FRAME("{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"ExpirationInSeconds\":600,"
                                     "\"TurnAuthServers\":[{\"Username\":\"u\",\"Password\":\"p\","
                                     "\"Urls\":[\"turn:relay.example.net:3478\"]}]}}",
                                     &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_FRAME_RESULT, frame.kind);
    TEST_ASSERT_EQUAL_INT64(3, frame.id.number);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_messaging_envelope_count(&frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_servers_read_value(&frame.document, frame.result, &servers));
    TEST_ASSERT_EQUAL_INT64(600, servers.expires_in_s);
    TEST_ASSERT_EQUAL_size_t(1, servers.count);
    TEST_ASSERT_EQUAL_STRING("turn:relay.example.net:3478", servers.servers[0].urls[0]);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, READ_FRAME("{\"jsonrpc\":\"2.0\",\"id\":4,\"result\":null}", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_FRAME_RESULT, frame.kind);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_ice_servers_read_value(&frame.document, frame.result, &servers));

    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_OK,
        READ_FRAME("{\"jsonrpc\":\"2.0\",\"id\":5,\"error\":{\"code\":-32000,\"message\":\"no\"}}", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_FRAME_ERROR, frame.kind);
    TEST_ASSERT_EQUAL_INT64(-32000, frame.error_code);
}

static void test_malformed_frames_are_refused(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, READ_FRAME("", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, READ_FRAME("[1,2]", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, READ_FRAME("{\"jsonrpc\":\"2.0\",\"id\":1}", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, READ_FRAME("{\"jsonrpc\":\"2.0\",\"result\":null}", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, READ_FRAME("{\"id\":1.5,\"result\":null}", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, READ_FRAME("{\"id\":1,\"method\":7}", &frame));
}

static void test_requests_of_the_service_are_told_apart(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          READ_FRAME("{\"jsonrpc\":\"2.0\",\"id\":\"p-1\",\"method\":\"System_Pong_v1_0\"}", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_FRAME_PONG, frame.kind);
    TEST_ASSERT_TRUE(frame.id.present);
    TEST_ASSERT_TRUE(frame.id.textual);
    TEST_ASSERT_EQUAL_STRING("p-1", frame.id.text);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, READ_FRAME("{\"jsonrpc\":\"2.0\",\"method\":\"Other_v9\"}", &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_FRAME_UNKNOWN, frame.kind);
    TEST_ASSERT_FALSE(frame.id.present);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_messaging_envelope_count(&frame));
}

static void test_envelopes_carry_signals(void)
{
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_OK,
        READ_FRAME("{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"Signaling_ReceiveMessage_v1_0\",\"params\":["
                   "{\"From\":\"" PLAYER "\",\"Message\":\"{\\\"params\\\":{\\\"netherNetId\\\":\\\"12345\\\","
                   "\\\"message\\\":\\\"CONNECTREQUEST 77 v=0\\\\r\\\\n\\\"},\\\"jsonrpc\\\":\\\"2.0\\\","
                   "\\\"method\\\":\\\"Signaling_WebRtc_v1_0\\\"}\",\"Id\":\"" MESSAGE "\"},"
                   "{\"From\":\"" PLAYER "\",\"Message\":\"{\\\"params\\\":{\\\"messageId\\\":\\\"" MESSAGE "\\\"},"
                   "\\\"method\\\":\\\"Signaling_DeliveryNotification_V1_0\\\"}\",\"Id\":\"x\"},"
                   "{\"From\":\"" PLAYER "\",\"Message\":\"{\\\"Code\\\":2,\\\"Message\\\":\\\"lost\\\"}\","
                   "\"Id\":\"" MESSAGE "\"},"
                   "{\"From\":\"" PLAYER "\",\"Message\":\"{\\\"method\\\":\\\"Later_v2\\\"}\",\"Id\":\"y\"},"
                   "{\"From\":\"" PLAYER "\",\"Message\":\"not json\",\"Id\":\"z\"},"
                   "7]}",
                   &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_FRAME_RECEIVE, frame.kind);
    TEST_ASSERT_EQUAL_INT64(9, frame.id.number);
    TEST_ASSERT_EQUAL_size_t(6, nethernet_messaging_envelope_count(&frame));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_messaging_envelope_read(&frame, 0, buffer, sizeof(buffer), &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_INNER_SIGNAL, envelope.kind);
    TEST_ASSERT_EQUAL_STRING(PLAYER, envelope.from);
    TEST_ASSERT_EQUAL_STRING(MESSAGE, envelope.id);
    TEST_ASSERT_EQUAL_STRING("12345", envelope.network_id);
    TEST_ASSERT_EQUAL_STRING("CONNECTREQUEST 77 v=0\r\n", envelope.signal);
    TEST_ASSERT_EQUAL_size_t(strlen(envelope.signal), envelope.signal_size);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_messaging_envelope_read(&frame, 1, buffer, sizeof(buffer), &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_INNER_DELIVERED, envelope.kind);
    TEST_ASSERT_EQUAL_STRING(MESSAGE, envelope.delivered);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_messaging_envelope_read(&frame, 2, buffer, sizeof(buffer), &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_INNER_ERROR, envelope.kind);
    TEST_ASSERT_EQUAL_INT64(2, envelope.error_code);
    TEST_ASSERT_EQUAL_STRING(MESSAGE, envelope.id);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_messaging_envelope_read(&frame, 3, buffer, sizeof(buffer), &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_INNER_UNKNOWN, envelope.kind);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_messaging_envelope_read(&frame, 4, buffer, sizeof(buffer), &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_messaging_envelope_read(&frame, 5, buffer, sizeof(buffer), &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_messaging_envelope_read(&frame, 6, buffer, sizeof(buffer), &envelope));
}

static void test_a_single_envelope_and_a_numeric_network_id_are_read(void)
{
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_OK,
        READ_FRAME("{\"jsonrpc\":\"2.0\",\"method\":\"Signaling_ReceiveMessage_v1_0\",\"params\":"
                   "{\"From\":\"" PLAYER "\",\"Message\":\"{\\\"params\\\":{\\\"netherNetId\\\":18446744073709551615,"
                   "\\\"message\\\":\\\"CANDIDATEADD 5 c\\\"},\\\"method\\\":\\\"Signaling_WebRtc_v1_0\\\"}\"}}",
                   &frame));
    TEST_ASSERT_FALSE(frame.id.present);
    TEST_ASSERT_EQUAL_size_t(1, nethernet_messaging_envelope_count(&frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_messaging_envelope_read(&frame, 0, buffer, sizeof(buffer), &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_MESSAGING_INNER_SIGNAL, envelope.kind);
    TEST_ASSERT_EQUAL_STRING("18446744073709551615", envelope.network_id);
    TEST_ASSERT_EQUAL_STRING("", envelope.id);
    TEST_ASSERT_EQUAL_STRING("CANDIDATEADD 5 c", envelope.signal);
}

static void test_envelopes_that_do_not_fit_are_refused(void)
{
    char small[64];
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_OK,
        READ_FRAME("{\"method\":\"Signaling_ReceiveMessage_v1_0\",\"params\":[{\"From\":\"" PLAYER "\","
                   "\"Message\":\"{\\\"params\\\":{\\\"netherNetId\\\":\\\"1\\\",\\\"message\\\":\\\"CANDIDATEADD 5 "
                   "candidate\\\"},\\\"method\\\":\\\"Signaling_WebRtc_v1_0\\\"}\"}]}",
                   &frame));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_messaging_envelope_read(&frame, 0, small, sizeof(small), &envelope));

    /* Room for the inner message alone leaves none for the signal. */
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_messaging_envelope_read(&frame, 0, buffer, 110, &envelope));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_messaging_envelope_read(&frame, 0, buffer, 160, &envelope));
}

/* Builds the answer of the session service around a token with the given claims. */
static size_t token_document(const char *claims, char *out, const size_t capacity)
{
    char encoded[512];
    encoded[nethernet_base64_encode(claims, strlen(claims), NETHERNET_BASE64_URL, encoded, sizeof(encoded) - 1)] = '\0';

    return (size_t)snprintf(out, capacity,
                            "{\"result\":{\"authorizationHeader\":\"MCToken eyJhbGciOiJFUzM4NCJ9.%s.c2ln\","
                            "\"validUntil\":\"2099-01-01T00:00:00Z\"}}",
                            encoded);
}

static void test_the_service_token_names_the_messaging_id(void)
{
    static nethernet_minecraft_token token;
    char document[1024];
    size_t size = token_document("{\"ipt\":\"x\",\"pmid\":\"" PLAYER "\",\"exp\":1}", document, sizeof(document));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_minecraft_token_read(document, size, &token));
    TEST_ASSERT_EQUAL_STRING(PLAYER, token.messaging_id);

    size = token_document("{\"exp\":1}", document, sizeof(document));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_minecraft_token_read(document, size, &token));
    TEST_ASSERT_EQUAL_STRING("", token.messaging_id);

    size = token_document("{\"pmid\":\"" PLAYER "-and-more-than-a-uuid-holds\"}", document, sizeof(document));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_minecraft_token_read(document, size, &token));
    TEST_ASSERT_EQUAL_STRING("", token.messaging_id);

    const char opaque[] = "{\"result\":{\"authorizationHeader\":\"MCToken opaque\","
                          "\"validUntil\":\"2099-01-01T00:00:00Z\"}}";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_minecraft_token_read(opaque, sizeof(opaque) - 1, &token));
    TEST_ASSERT_EQUAL_STRING("MCToken opaque", token.authorization);
    TEST_ASSERT_EQUAL_STRING("", token.messaging_id);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_calls_are_written_as_the_game_writes_them);
    RUN_TEST(test_small_destinations_are_reported);
    RUN_TEST(test_replies_echo_the_identifier);
    RUN_TEST(test_answers_carry_results_and_errors);
    RUN_TEST(test_malformed_frames_are_refused);
    RUN_TEST(test_requests_of_the_service_are_told_apart);
    RUN_TEST(test_envelopes_carry_signals);
    RUN_TEST(test_a_single_envelope_and_a_numeric_network_id_are_read);
    RUN_TEST(test_envelopes_that_do_not_fit_are_refused);
    RUN_TEST(test_the_service_token_names_the_messaging_id);

    return UNITY_END();
}
