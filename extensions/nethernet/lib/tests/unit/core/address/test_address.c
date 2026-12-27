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
 * @file test_address.c
 * @brief Tests for nethernet_address parsing, formatting and comparison.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/address.h"
#include "core/address/address_compare.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static nethernet_address parsed(const char *text)
{
    nethernet_address address;
    TEST_ASSERT_EQUAL_INT_MESSAGE(NETHERNET_STATUS_OK, nethernet_address_parse(text, &address), text);

    return address;
}

static void assert_round_trip(const char *text, const char *expected)
{
    const nethernet_address address = parsed(text);
    char buffer[NETHERNET_ADDRESS_TEXT_CAPACITY];
    const size_t length = nethernet_address_format(&address, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_STRING(expected, buffer);
    TEST_ASSERT_EQUAL_size_t(strlen(expected), length);
}

static void test_ipv4_with_and_without_port(void)
{
    nethernet_address address = parsed("192.0.2.7:19132");
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV4, address.family);
    TEST_ASSERT_EQUAL_UINT16(19132, address.port);

    address = parsed("10.0.0.1");
    TEST_ASSERT_EQUAL_UINT16(0, address.port);
}

static void test_ipv6_with_brackets_port_and_zone(void)
{
    nethernet_address address = parsed("[2001:db8::1]:7551");
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV6, address.family);
    TEST_ASSERT_EQUAL_UINT16(7551, address.port);

    address = parsed("[fe80::1%3]:19132");
    TEST_ASSERT_EQUAL_UINT32(3, address.scope_id);

    address = parsed("::1");
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV6, address.family);
    TEST_ASSERT_EQUAL_UINT16(0, address.port);

    address = parsed("[::]");
    TEST_ASSERT_EQUAL_UINT16(0, address.port);
}

static void test_rejects_invalid_text(void)
{
    const char *invalid[] = {
        "",       "1.2.3.4:",         "1.2.3.4:65536", "1.2.3.4:12a", "example.com:19132", "[::1",   "[::1]19132",
        "[::1]:", "[fe80::1%eth0]:1", "[fe80::1%]:1",  "[1.2.3.4]:1", "1.2.3.4]:1",        "::1]:5", "[::1]:5:6",
    };

    for (size_t index = 0; index < sizeof(invalid) / sizeof(invalid[0]); index++) {
        nethernet_address address;
        TEST_ASSERT_EQUAL_INT_MESSAGE(NETHERNET_STATUS_MALFORMED, nethernet_address_parse(invalid[index], &address),
                                      invalid[index]);
    }
}

static void test_format_round_trips(void)
{
    assert_round_trip("192.0.2.7:19132", "192.0.2.7:19132");
    assert_round_trip("10.0.0.1", "10.0.0.1:0");
    assert_round_trip("[::]:19132", "[::]:19132");
    assert_round_trip("[2001:DB8:0:0:0:0:0:1]:80", "[2001:db8::1]:80");
    assert_round_trip("[fe80::1%12]:19132", "[fe80::1%12]:19132");
    assert_round_trip("[ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff%4294967295]:65535",
                      "[ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff%4294967295]:65535");
}

static void test_format_reports_a_small_buffer(void)
{
    const nethernet_address address = parsed("192.0.2.7:19132");
    char buffer[15];
    TEST_ASSERT_EQUAL_size_t(0, nethernet_address_format(&address, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL_STRING("", buffer);

    char exact[16];
    TEST_ASSERT_EQUAL_size_t(15, nethernet_address_format(&address, exact, sizeof(exact)));
}

static void test_format_of_an_unspecified_address_is_empty(void)
{
    const nethernet_address address = {.family = NETHERNET_ADDRESS_UNSPECIFIED};
    char buffer[8] = "x";
    TEST_ASSERT_EQUAL_size_t(0, nethernet_address_format(&address, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL_STRING("", buffer);
}

static void test_equal(void)
{
    const nethernet_address left = parsed("192.0.2.7:19132");
    nethernet_address same = parsed("192.0.2.7:19132");
    const nethernet_address other_port = parsed("192.0.2.7:19133");
    const nethernet_address mapped = parsed("[::ffff:192.0.2.7]:19132");
    same.ip[9] = 0xaa;

    TEST_ASSERT_TRUE(nethernet_address_equal(&left, &same));
    TEST_ASSERT_FALSE(nethernet_address_equal(&left, &other_port));
    TEST_ASSERT_FALSE(nethernet_address_equal(&left, &mapped));
    TEST_ASSERT_FALSE(nethernet_address_equal(&left, NULL));
}

/* A received datagram has a zone, an address read from text or STUN has none. */
static void test_comparisons_between_sources_leave_the_zone_out(void)
{
    nethernet_address received;
    nethernet_address resolved;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("[fe80::1%4]:3478", &received));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("[fe80::1]:3478", &resolved));
    TEST_ASSERT_FALSE(nethernet_address_equal(&received, &resolved));
    TEST_ASSERT_TRUE(nethernet_address_same_endpoint(&received, &resolved));

    resolved.port = 1;
    TEST_ASSERT_FALSE(nethernet_address_same_endpoint(&received, &resolved));
    TEST_ASSERT_TRUE(nethernet_address_same_ip(&received, &resolved));

    resolved.ip[15] = 2;
    TEST_ASSERT_FALSE(nethernet_address_same_ip(&received, &resolved));
    TEST_ASSERT_TRUE(nethernet_address_same_site(&received, &resolved));

    resolved.ip[7] = 1;
    TEST_ASSERT_FALSE(nethernet_address_same_site(&received, &resolved));
}

static void test_null_arguments(void)
{
    nethernet_address address;
    char buffer[8];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_address_parse(NULL, &address));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_address_parse("1.2.3.4", NULL));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_address_format(NULL, buffer, sizeof(buffer)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ipv4_with_and_without_port);
    RUN_TEST(test_ipv6_with_brackets_port_and_zone);
    RUN_TEST(test_rejects_invalid_text);
    RUN_TEST(test_format_round_trips);
    RUN_TEST(test_format_reports_a_small_buffer);
    RUN_TEST(test_format_of_an_unspecified_address_is_empty);
    RUN_TEST(test_equal);
    RUN_TEST(test_comparisons_between_sources_leave_the_zone_out);
    RUN_TEST(test_null_arguments);

    return UNITY_END();
}
