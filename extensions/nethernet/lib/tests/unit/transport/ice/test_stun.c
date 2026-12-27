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
 * @file test_stun.c
 * @brief Tests for STUN parsing and writing, including the RFC 5769 sample messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "security/crypto/crypto_library/crypto_library.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"
#include "unity.h"

static const char rfc5769_password[] = "VOkJxbRl1RmTxUk/WvJxBt";

static const uint8_t rfc5769_request[] = {
    0x00, 0x01, 0x00, 0x58, 0x21, 0x12, 0xa4, 0x42, 0xb7, 0xe7, 0xa7, 0x01, 0xbc, 0x34, 0xd6, 0x86, 0xfa, 0x87,
    0xdf, 0xae, 0x80, 0x22, 0x00, 0x10, 0x53, 0x54, 0x55, 0x4e, 0x20, 0x74, 0x65, 0x73, 0x74, 0x20, 0x63, 0x6c,
    0x69, 0x65, 0x6e, 0x74, 0x00, 0x24, 0x00, 0x04, 0x6e, 0x00, 0x01, 0xff, 0x80, 0x29, 0x00, 0x08, 0x93, 0x2f,
    0xf9, 0xb1, 0x51, 0x26, 0x3b, 0x36, 0x00, 0x06, 0x00, 0x09, 0x65, 0x76, 0x74, 0x6a, 0x3a, 0x68, 0x36, 0x76,
    0x59, 0x20, 0x20, 0x20, 0x00, 0x08, 0x00, 0x14, 0x9a, 0xea, 0xa7, 0x0c, 0xbf, 0xd8, 0xcb, 0x56, 0x78, 0x1e,
    0xf2, 0xb5, 0xb2, 0xd3, 0xf2, 0x49, 0xc1, 0xb5, 0x71, 0xa2, 0x80, 0x28, 0x00, 0x04, 0xe5, 0x7a, 0x3b, 0xcf,
};

static const uint8_t rfc5769_response[] = {
    0x01, 0x01, 0x00, 0x3c, 0x21, 0x12, 0xa4, 0x42, 0xb7, 0xe7, 0xa7, 0x01, 0xbc, 0x34, 0xd6, 0x86,
    0xfa, 0x87, 0xdf, 0xae, 0x80, 0x22, 0x00, 0x0b, 0x74, 0x65, 0x73, 0x74, 0x20, 0x76, 0x65, 0x63,
    0x74, 0x6f, 0x72, 0x20, 0x00, 0x20, 0x00, 0x08, 0x00, 0x01, 0xa1, 0x47, 0xe1, 0x12, 0xa6, 0x43,
    0x00, 0x08, 0x00, 0x14, 0x2b, 0x91, 0xf5, 0x99, 0xfd, 0x9e, 0x90, 0xc3, 0x8c, 0x74, 0x89, 0xf9,
    0x2a, 0xf9, 0xba, 0x53, 0xf0, 0x6b, 0xe7, 0xd7, 0x80, 0x28, 0x00, 0x04, 0xc0, 0x7d, 0x4c, 0x96,
};

static nethernet_hmac_key key;

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_hmac_key_import_sha1(&key, rfc5769_password, strlen(rfc5769_password)));
}

void tearDown(void)
{
    nethernet_hmac_key_destroy(&key);
}

static void test_parses_the_rfc5769_request(void)
{
    nethernet_stun_message message;
    TEST_ASSERT_TRUE(nethernet_stun_message_is_stun(rfc5769_request, sizeof(rfc5769_request)));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_stun_message_parse(rfc5769_request, sizeof(rfc5769_request), &message));
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_STUN_BINDING_REQUEST, message.type);
    TEST_ASSERT_TRUE(message.has_fingerprint);
    TEST_ASSERT_TRUE(nethernet_stun_message_check_integrity(&message, &key));

    uint32_t priority = 0;
    uint64_t tie_breaker = 0;
    TEST_ASSERT_TRUE(nethernet_stun_message_read_u32(&message, NETHERNET_STUN_ATTRIBUTE_PRIORITY, &priority));
    TEST_ASSERT_EQUAL_HEX32(0x6e0001ffu, priority);
    TEST_ASSERT_TRUE(nethernet_stun_message_read_u64(&message, NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLED, &tie_breaker));
    TEST_ASSERT_EQUAL_HEX64(0x932ff9b151263b36ull, tie_breaker);

    const uint8_t *username = NULL;
    size_t username_size = 0;
    TEST_ASSERT_TRUE(nethernet_stun_message_find(&message, NETHERNET_STUN_ATTRIBUTE_USERNAME, &username,
                                                 &username_size));
    TEST_ASSERT_EQUAL_size_t(9, username_size);
    TEST_ASSERT_EQUAL_MEMORY("evtj:h6vY", username, 9);
    TEST_ASSERT_FALSE(nethernet_stun_message_find(&message, NETHERNET_STUN_ATTRIBUTE_USE_CANDIDATE, &username,
                                                  &username_size));
}

static void test_parses_the_rfc5769_response(void)
{
    nethernet_stun_message message;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_stun_message_parse(rfc5769_response, sizeof(rfc5769_response), &message));
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_STUN_BINDING_SUCCESS, message.type);
    TEST_ASSERT_TRUE(nethernet_stun_message_check_integrity(&message, &key));

    nethernet_address mapped;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_read_xor_address(
                                               &message, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, &mapped));
    nethernet_address expected;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("192.0.2.1:32853", &expected));
    TEST_ASSERT_TRUE(nethernet_address_equal(&expected, &mapped));
}

static void test_integrity_fails_with_a_wrong_key_or_tampering(void)
{
    nethernet_hmac_key other;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_hmac_key_import_sha1(&other, "wrong", 5));
    nethernet_stun_message message;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_stun_message_parse(rfc5769_request, sizeof(rfc5769_request), &message));
    TEST_ASSERT_FALSE(nethernet_stun_message_check_integrity(&message, &other));
    nethernet_hmac_key_destroy(&other);

    uint8_t tampered[sizeof(rfc5769_request)];
    memcpy(tampered, rfc5769_request, sizeof(tampered));
    tampered[45] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_stun_message_parse(tampered, sizeof(tampered), &message));
}

static void test_rejects_malformed_messages(void)
{
    nethernet_stun_message message;
    uint8_t buffer[sizeof(rfc5769_request)];

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_stun_message_parse(rfc5769_request, 19, &message));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_stun_message_parse(rfc5769_request, sizeof(rfc5769_request) - 4, &message));

    memcpy(buffer, rfc5769_request, sizeof(buffer));
    buffer[4] = 0;
    TEST_ASSERT_FALSE(nethernet_stun_message_is_stun(buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_stun_message_parse(buffer, sizeof(buffer), &message));

    memcpy(buffer, rfc5769_request, sizeof(buffer));
    buffer[23] = 0xff;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_stun_message_parse(buffer, sizeof(buffer), &message));

    const uint8_t dtls_record[] = {0x16, 0xfe, 0xfd, 0x00, 0x00};
    TEST_ASSERT_FALSE(nethernet_stun_message_is_stun(dtls_record, sizeof(dtls_record)));
}

static void test_written_messages_round_trip(void)
{
    const uint8_t transaction[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    nethernet_address mapped;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("[2001:db8::7]:19132", &mapped));
    uint8_t buffer[512];
    nethernet_stun_writer writer;

    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_STUN_BINDING_SUCCESS, transaction);
    nethernet_stun_writer_add(&writer, NETHERNET_STUN_ATTRIBUTE_USERNAME, "abcde:fgh", 9);
    nethernet_stun_writer_add_u32(&writer, NETHERNET_STUN_ATTRIBUTE_PRIORITY, 0x12345678u);
    nethernet_stun_writer_add_u64(&writer, NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLING, 0x0102030405060708ull);
    nethernet_stun_writer_add(&writer, NETHERNET_STUN_ATTRIBUTE_USE_CANDIDATE, NULL, 0);
    nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, &mapped);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_add_integrity(&writer, &key));
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, true, &size));
    TEST_ASSERT_EQUAL_size_t(0, size % 4);

    nethernet_stun_message message;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_parse(buffer, size, &message));
    TEST_ASSERT_EQUAL_MEMORY(transaction, message.transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE);
    TEST_ASSERT_TRUE(nethernet_stun_message_check_integrity(&message, &key));

    const uint8_t *value = NULL;
    size_t value_size = 0;
    TEST_ASSERT_TRUE(nethernet_stun_message_find(&message, NETHERNET_STUN_ATTRIBUTE_USE_CANDIDATE, &value,
                                                 &value_size));
    TEST_ASSERT_EQUAL_size_t(0, value_size);

    nethernet_address read_back;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_read_xor_address(
                                               &message, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, &read_back));
    TEST_ASSERT_TRUE(nethernet_address_equal(&mapped, &read_back));
}

static void test_error_code_round_trip(void)
{
    const uint8_t transaction[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {0};
    uint8_t buffer[128];
    nethernet_stun_writer writer;

    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_STUN_BINDING_ERROR, transaction);
    nethernet_stun_writer_add_error_code(&writer, 487, "Role Conflict");
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, false, &size));

    nethernet_stun_message message;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_parse(buffer, size, &message));
    TEST_ASSERT_FALSE(message.has_fingerprint);
    uint16_t code = 0;
    TEST_ASSERT_TRUE(nethernet_stun_message_read_error_code(&message, &code));
    TEST_ASSERT_EQUAL_UINT16(487, code);
}

static void test_writer_reports_a_small_buffer(void)
{
    const uint8_t transaction[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {0};
    uint8_t buffer[30];
    nethernet_stun_writer writer;

    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_STUN_BINDING_REQUEST, transaction);
    nethernet_stun_writer_add(&writer, NETHERNET_STUN_ATTRIBUTE_USERNAME, "a-long-user-name", 16);
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL, nethernet_stun_writer_finish(&writer, true, &size));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parses_the_rfc5769_request);
    RUN_TEST(test_parses_the_rfc5769_response);
    RUN_TEST(test_integrity_fails_with_a_wrong_key_or_tampering);
    RUN_TEST(test_rejects_malformed_messages);
    RUN_TEST(test_written_messages_round_trip);
    RUN_TEST(test_error_code_round_trip);
    RUN_TEST(test_writer_reports_a_small_buffer);

    return UNITY_END();
}
