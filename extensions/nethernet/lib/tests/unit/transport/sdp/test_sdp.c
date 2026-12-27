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
 * @file test_sdp.c
 * @brief Tests for SDP candidate lines and session descriptions.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/encoding/text_builder.h"
#include "transport/sdp/sdp_candidate.h"
#include "transport/sdp/sdp_description.h"
#include "unity.h"

static const char offer[] = "v=0\r\n"
                            "o=- 8735254407289596231 2 IN IP4 127.0.0.1\r\n"
                            "s=-\r\n"
                            "t=0 0\r\n"
                            "a=group:BUNDLE 0\r\n"
                            "a=extmap-allow-mixed\r\n"
                            "a=msid-semantic: WMS\r\n"
                            "m=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n"
                            "c=IN IP4 0.0.0.0\r\n"
                            "a=candidate:1 1 udp 2122260223 192.168.1.20 52101 typ host generation 0\r\n"
                            "a=candidate:2 1 tcp 1518280447 192.168.1.20 9 typ host tcptype active\r\n"
                            "a=ice-ufrag:Zx9q\r\n"
                            "a=ice-pwd:3fQe8nV7mUo1yQx2Lz6bTr0P\r\n"
                            "a=ice-options:trickle\r\n"
                            "a=fingerprint:sha-256 "
                            "0A:1B:2C:3D:4E:5F:60:71:82:93:A4:B5:C6:D7:E8:F9:"
                            "0a:1b:2c:3d:4e:5f:60:71:82:93:a4:b5:c6:d7:e8:f9\r\n"
                            "a=setup:actpass\r\n"
                            "a=mid:0\r\n"
                            "a=sctp-port:5000\r\n"
                            "a=max-message-size:262144\r\n";

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_parses_a_bedrock_style_offer(void)
{
    nethernet_sdp_description description;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sdp_description_parse(offer, strlen(offer), &description));
    TEST_ASSERT_EQUAL_UINT64(8735254407289596231u, description.session_id);
    TEST_ASSERT_TRUE(description.data_channel);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(description.ice_ufrag, "Zx9q"));
    TEST_ASSERT_TRUE(nethernet_text_view_equals(description.ice_password, "3fQe8nV7mUo1yQx2Lz6bTr0P"));
    TEST_ASSERT_TRUE(description.has_fingerprint);
    TEST_ASSERT_EQUAL_HEX8(0x0a, description.fingerprint[0]);
    TEST_ASSERT_EQUAL_HEX8(0xf9, description.fingerprint[31]);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SDP_SETUP_ACTPASS, description.setup);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(description.mid, "0"));
    TEST_ASSERT_EQUAL_UINT16(5000, description.sctp_port);
    TEST_ASSERT_EQUAL_UINT32(262144, description.max_message_size);
    TEST_ASSERT_EQUAL_size_t(2, description.candidate_count);
    TEST_ASSERT_NULL(description.identity.data);

    nethernet_ice_candidate candidate;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_sdp_candidate_parse(description.candidates[0].data, description.candidates[0].size,
                                                        &candidate));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_CANDIDATE_HOST, candidate.type);
    TEST_ASSERT_EQUAL_UINT32(2122260223u, candidate.priority);
    TEST_ASSERT_EQUAL_UINT16(52101, candidate.address.port);
    TEST_ASSERT_EQUAL_UINT8(192, candidate.address.ip[0]);
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_MALFORMED,
        nethernet_sdp_candidate_parse(description.candidates[1].data, description.candidates[1].size, &candidate));
}

static void test_rejects_incomplete_descriptions(void)
{
    nethernet_sdp_description description;
    char copy[sizeof(offer)];
    memcpy(copy, offer, sizeof(offer));
    char *fingerprint = strstr(copy, "a=fingerprint");
    TEST_ASSERT_NOT_NULL(fingerprint);
    fingerprint[2] = 'x';
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_sdp_description_parse(copy, strlen(copy), &description));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_sdp_description_parse("v=0\n", 4, &description));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_sdp_description_parse(offer + 5, strlen(offer) - 5, &description));
}

static void test_candidate_round_trip_and_rejections(void)
{
    const nethernet_ice_candidate candidate = {
        .type = NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE,
        .address =
            {
                .family = NETHERNET_ADDRESS_IPV6,
                .port = 19132,
                .scope_id = 0,
                .ip = {0x20, 0x01, 0x0d, 0xb8, [15] = 1},
            },
        .priority = 1686052607u,
    };
    char line[128];
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_sdp_candidate_format(&candidate, "7", line, sizeof(line), &size));
    TEST_ASSERT_EQUAL_STRING("candidate:7 1 udp 1686052607 2001:db8::1 19132 typ srflx raddr 0.0.0.0 rport 0", line);
    nethernet_ice_candidate parsed;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sdp_candidate_parse(line, size, &parsed));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE, parsed.type);
    TEST_ASSERT_TRUE(nethernet_address_equal(&candidate.address, &parsed.address));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL,
                          nethernet_sdp_candidate_format(&candidate, "7", line, 10, &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_sdp_candidate_format(&candidate, "", line, 128, &size));

    char signal[256];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_sdp_candidate_format_signal(&candidate, 7, "frag", signal, sizeof(signal), &size));
    TEST_ASSERT_EQUAL_STRING("candidate:7 1 udp 1686052607 2001:db8::1 19132 typ srflx raddr 0.0.0.0 rport 0 "
                             "generation 0 ufrag frag network-id 7 network-cost 0",
                             signal);
    TEST_ASSERT_EQUAL_size_t(strlen(signal), size);

    const char *rejected[] = {
        "candidate:1 2 udp 1 10.0.0.1 5 typ host", "candidate:1 1 udp 1 host.local 5 typ host",
        "candidate:1 1 udp 1 10.0.0.1 0 typ host", "candidate:1 1 udp 1 10.0.0.1 5 typ wild",
        "candidate:1 1 udp 1 10.0.0.1 5",
    };

    for (size_t index = 0; index < sizeof(rejected) / sizeof(rejected[0]); ++index) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                              nethernet_sdp_candidate_parse(rejected[index], strlen(rejected[index]), &parsed));
    }

    const char *accepted = "a=candidate:9 1 UDP 5 10.0.0.1 5 typ relay raddr 1.2.3.4 rport 9\r\n";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sdp_candidate_parse(accepted, strlen(accepted), &parsed));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_CANDIDATE_RELAYED, parsed.type);
}

static void test_local_description_round_trips(void)
{
    nethernet_ice_credentials credentials;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_credentials_set("abcd", "0123456789abcdefghijkl", &credentials));
    uint8_t fingerprint[NETHERNET_SHA256_SIZE];

    for (size_t index = 0; index < sizeof(fingerprint); ++index) {
        fingerprint[index] = (uint8_t)(index * 7);
    }

    nethernet_ice_candidate candidate = {
        .type = NETHERNET_ICE_CANDIDATE_HOST,
        .address = {.family = NETHERNET_ADDRESS_IPV4, .port = 7551, .scope_id = 0, .ip = {10, 0, 0, 5}},
        .priority = 99,
    };
    const nethernet_sdp_local_description local = {
        .session_id = 42,
        .credentials = &credentials,
        .fingerprint = fingerprint,
        .setup = NETHERNET_SDP_SETUP_ACTIVE,
        .mid = "0",
        .max_message_size = 262144,
        .identity = "signed-identity",
        .trickle = false,
        .candidates = &candidate,
        .candidate_count = 1,
    };
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL, nethernet_sdp_description_write(&local, NULL, 0, &size));
    char text[1024];
    TEST_ASSERT_LESS_THAN_size_t(sizeof(text), size);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sdp_description_write(&local, text, sizeof(text), &size));
    TEST_ASSERT_EQUAL_size_t(strlen(text), size);

    nethernet_sdp_description parsed;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sdp_description_parse(text, size, &parsed));
    TEST_ASSERT_EQUAL_UINT64(42, parsed.session_id);
    TEST_ASSERT_EQUAL_MEMORY(fingerprint, parsed.fingerprint, sizeof(fingerprint));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SDP_SETUP_ACTIVE, parsed.setup);
    TEST_ASSERT_TRUE(nethernet_text_view_equals(parsed.identity, "signed-identity"));
    TEST_ASSERT_TRUE(nethernet_text_view_equals(parsed.ice_ufrag, "abcd"));
    TEST_ASSERT_EQUAL_size_t(1, parsed.candidate_count);
    TEST_ASSERT_EQUAL_UINT32(262144, parsed.max_message_size);
    TEST_ASSERT_LESS_THAN(strstr(text, "m=application") - text, strstr(text, "a=identity") - text);
    TEST_ASSERT_NULL(strstr(text, "trickle"));
}

static void test_text_builder_measures_overflow(void)
{
    char buffer[4];
    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, buffer, sizeof(buffer));
    nethernet_text_builder_append_string(&builder, "ab");
    nethernet_text_builder_append_hex(&builder, (const uint8_t[]){0xab, 0x01}, 2, '\0');
    TEST_ASSERT_EQUAL_size_t(6, builder.size);
    TEST_ASSERT_FALSE(nethernet_text_builder_finish(&builder));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parses_a_bedrock_style_offer);
    RUN_TEST(test_rejects_incomplete_descriptions);
    RUN_TEST(test_candidate_round_trip_and_rejections);
    RUN_TEST(test_local_description_round_trips);
    RUN_TEST(test_text_builder_measures_overflow);

    return UNITY_END();
}
