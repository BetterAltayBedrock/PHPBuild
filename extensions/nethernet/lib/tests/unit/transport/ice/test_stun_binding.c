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
 * @file test_stun_binding.c
 * @brief Tests of the Binding transaction codec and of the STUN and TURN server URLs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "transport/ice/ice_server_url.h"
#include "transport/ice/stun_binding.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"
#include "unity.h"

static const uint8_t transaction[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static size_t write_response(const uint16_t type, const uint8_t *id, const nethernet_address *mapped, uint8_t *out,
                             const size_t capacity)
{
    nethernet_stun_writer writer;
    size_t size = 0;
    nethernet_stun_writer_begin(&writer, out, capacity, type, id);

    if (mapped != NULL) {
        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, mapped);
    } else if (type == NETHERNET_STUN_BINDING_ERROR) {
        nethernet_stun_writer_add_error_code(&writer, 400, "Bad Request");
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, true, &size));

    return size;
}

static void test_request_is_a_binding_request_with_fingerprint(void)
{
    uint8_t request[NETHERNET_STUN_BINDING_REQUEST_SIZE];
    nethernet_stun_message message;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_binding_request_write(transaction, request));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_parse(request, sizeof(request), &message));
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_STUN_BINDING_REQUEST, message.type);
    TEST_ASSERT_TRUE(message.has_fingerprint);
    TEST_ASSERT_EQUAL_MEMORY(transaction, message.transaction_id, sizeof(transaction));
    TEST_ASSERT_FALSE(nethernet_stun_binding_is_response(request, sizeof(request)));
}

static void test_success_response_gives_the_mapped_address(void)
{
    uint8_t response[64];
    const nethernet_address mapped = {.family = NETHERNET_ADDRESS_IPV4, .port = 40000, .scope_id = 0,
                                      .ip = {203, 0, 113, 7}};
    nethernet_address read;
    size_t size = write_response(NETHERNET_STUN_BINDING_SUCCESS, transaction, &mapped, response, sizeof(response));
    TEST_ASSERT_TRUE(nethernet_stun_binding_is_response(response, size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_stun_binding_response_read(response, size, transaction, &read));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV4, read.family);
    TEST_ASSERT_EQUAL_UINT16(40000, read.port);
    TEST_ASSERT_EQUAL_MEMORY(mapped.ip, read.ip, 4);

    const nethernet_address v6 = {
        .family = NETHERNET_ADDRESS_IPV6,
        .port = 5000,
        .scope_id = 0,
        .ip = {0x20, 0x01, 0x0d, 0xb8, [15] = 9},
    };
    size = write_response(NETHERNET_STUN_BINDING_SUCCESS, transaction, &v6, response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_stun_binding_response_read(response, size, transaction, &read));
    TEST_ASSERT_EQUAL_MEMORY(v6.ip, read.ip, 16);
}

static void test_other_responses_are_told_apart(void)
{
    uint8_t response[64];
    const uint8_t other[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {9};
    const nethernet_address mapped = {.family = NETHERNET_ADDRESS_IPV4, .port = 1, .scope_id = 0, .ip = {192, 0, 2, 1}};
    nethernet_address read;
    size_t size = write_response(NETHERNET_STUN_BINDING_SUCCESS, other, &mapped, response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_stun_binding_response_read(response, size, transaction, &read));
    size = write_response(NETHERNET_STUN_BINDING_ERROR, transaction, NULL, response, sizeof(response));
    TEST_ASSERT_TRUE(nethernet_stun_binding_is_response(response, size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CONNECTION_REFUSED,
                          nethernet_stun_binding_response_read(response, size, transaction, &read));
    size = write_response(NETHERNET_STUN_BINDING_SUCCESS, transaction, NULL, response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_stun_binding_response_read(response, size, transaction, &read));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_stun_binding_response_read(response, 10, transaction, &read));
    static const uint8_t dtls[] = {22, 254, 253, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_FALSE(nethernet_stun_binding_is_response(dtls, sizeof(dtls)));
}

static void test_server_urls(void)
{
    nethernet_ice_server_url url;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_server_url_parse("stun:stun.example.net", &url));
    TEST_ASSERT_EQUAL_STRING("stun.example.net", url.host);
    TEST_ASSERT_EQUAL_UINT16(3478, url.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_server_url_parse("stun:stun.example.net:19302", &url));
    TEST_ASSERT_EQUAL_UINT16(19302, url.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_server_url_parse("turn:relay.example.net:3478?transport=udp", &url));
    TEST_ASSERT_EQUAL_STRING("relay.example.net", url.host);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_server_url_parse("turn:relay.example.net", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_server_url_parse("stun:[2001:db8::1]:5349", &url));
    TEST_ASSERT_EQUAL_STRING("2001:db8::1", url.host);
    TEST_ASSERT_EQUAL_UINT16(5349, url.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_server_url_parse("stun:[::1]", &url));
    TEST_ASSERT_EQUAL_STRING("::1", url.host);
    TEST_ASSERT_EQUAL_UINT16(3478, url.port);

    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_TRANSPORT_UDP, url.transport);
    TEST_ASSERT_FALSE(url.relay);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_server_url_parse("turn:relay.example.net?transport=tcp", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_TRANSPORT_TCP, url.transport);
    TEST_ASSERT_EQUAL_UINT16(3478, url.port);
    TEST_ASSERT_TRUE(url.relay);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_server_url_parse("turns:relay.example.net", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_TRANSPORT_TLS, url.transport);
    TEST_ASSERT_EQUAL_UINT16(5349, url.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_server_url_parse("turns:relay.example.net:443?transport=tcp", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_TRANSPORT_TLS, url.transport);
    TEST_ASSERT_EQUAL_UINT16(443, url.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_server_url_parse("turn:relay.example.net?transport=udp", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_TRANSPORT_UDP, url.transport);

    nethernet_ice_server_url other;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_server_url_parse("turn:relay.example.net:3478", &other));
    TEST_ASSERT_TRUE(nethernet_ice_server_url_same(&url, &other));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_server_url_parse("turn:relay.example.net?transport=tcp", &other));
    TEST_ASSERT_FALSE(nethernet_ice_server_url_same(&url, &other));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_server_url_parse("turns:relay.example.net?transport=udp", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_TRANSPORT_DTLS, url.transport);
    TEST_ASSERT_EQUAL_UINT16(NETHERNET_ICE_SERVER_DEFAULT_TLS_PORT, url.port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_ice_server_url_parse("turns:relay.example.net?transport=xyz", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_ice_server_url_parse("turn:relay.example.net?transport=sctp", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_ice_server_url_parse("turn:relay.example.net?other=tcp", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_ice_server_url_parse("stun:host?transport=udp", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_ice_server_url_parse("stuns:a", &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_ice_server_url_parse("http://a", &url));

    static const char *const malformed[] = {
        "stun:",       "stun::3478",     "stun:host:0", "stun:host:65536", "stun:host:x",   "stun:[::1",
        "stun:[::1]x", "stun:user@host", "stun:host:",  "stun:host?x=1",   "stun:a/b:3478",
    };

    for (size_t index = 0; index < sizeof(malformed) / sizeof(malformed[0]); ++index) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(NETHERNET_STATUS_MALFORMED,
                                      nethernet_ice_server_url_parse(malformed[index], &url), malformed[index]);
    }

    char long_url[300] = "stun:";
    memset(long_url + 5, 'a', 260);
    long_url[265] = '\0';
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_ice_server_url_parse(long_url, &url));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_ice_server_url_parse(NULL, &url));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_request_is_a_binding_request_with_fingerprint);
    RUN_TEST(test_success_response_gives_the_mapped_address);
    RUN_TEST(test_other_responses_are_told_apart);
    RUN_TEST(test_server_urls);

    return UNITY_END();
}
