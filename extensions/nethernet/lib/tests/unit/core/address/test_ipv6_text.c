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
 * @file test_ipv6_text.c
 * @brief Tests for IPv6 text, including the canonical form of RFC 5952.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/address/ipv6_text.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static bool parse(const char *text, uint8_t out_ip[16])
{
    return nethernet_ipv6_text_parse(text, strlen(text), out_ip);
}

static void assert_canonical(const char *input, const char *expected)
{
    uint8_t ip[16];
    TEST_ASSERT_TRUE_MESSAGE(parse(input, ip), input);

    char buffer[64];
    const size_t length = nethernet_ipv6_text_format(ip, buffer, sizeof(buffer));
    buffer[length] = '\0';
    TEST_ASSERT_EQUAL_STRING(expected, buffer);
}

static void test_parses_compressed_and_full_forms(void)
{
    uint8_t ip[16];
    uint8_t loopback[16] = {0};
    loopback[15] = 1;
    TEST_ASSERT_TRUE(parse("::1", ip));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(loopback, ip, 16);

    const uint8_t full[16] = {0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5};
    TEST_ASSERT_TRUE(parse("2001:db8:0:1:2:3:4:5", ip));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(full, ip, 16);

    const uint8_t mapped[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 192, 0, 2, 7};
    TEST_ASSERT_TRUE(parse("::ffff:192.0.2.7", ip));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(mapped, ip, 16);

    const uint8_t zeros[16] = {0};
    TEST_ASSERT_TRUE(parse("::", ip));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(zeros, ip, 16);
}

static void test_rejects_invalid_text(void)
{
    uint8_t ip[16];
    const char *invalid[] = {
        "",
        ":",
        ":::",
        "1::2::3",
        "1:2:3:4:5:6:7",
        "1:2:3:4:5:6:7:8:9",
        "1:2:3:4:5:6:7:8::",
        "12345::",
        "g::1",
        "1:2:",
        ":1:2:3:4:5:6:7",
        "::1.2.3",
        "1.2.3.4::",
        "::1.2.3.4:5",
        "1:2:3:4:5:6:7:1.2.3.4",
    };

    for (size_t index = 0; index < sizeof(invalid) / sizeof(invalid[0]); index++) {
        TEST_ASSERT_FALSE_MESSAGE(parse(invalid[index], ip), invalid[index]);
    }
}

static void test_canonical_form(void)
{
    assert_canonical("::", "::");
    assert_canonical("0:0:0:0:0:0:0:1", "::1");
    assert_canonical("2001:DB8:0:0:0:0:0:1", "2001:db8::1");
    assert_canonical("2001:db8:0:1:0:0:0:1", "2001:db8:0:1::1");
    assert_canonical("1:0:0:2:0:0:3:4", "1::2:0:0:3:4");
    assert_canonical("1:0:2:3:4:5:6:7", "1:0:2:3:4:5:6:7");
    assert_canonical("1:2:3:4:5:6:0:0", "1:2:3:4:5:6::");
    assert_canonical("0:0:0:0:0:ffff:c000:207", "::ffff:192.0.2.7");
    assert_canonical("fe80:0000:0000:0000:0204:61ff:fe9d:f156", "fe80::204:61ff:fe9d:f156");
}

static void test_format_reports_a_small_buffer(void)
{
    uint8_t ip[16];
    TEST_ASSERT_TRUE(parse("2001:db8::1", ip));
    char buffer[11];
    TEST_ASSERT_EQUAL_size_t(0, nethernet_ipv6_text_format(ip, buffer, 10));
    TEST_ASSERT_EQUAL_size_t(11, nethernet_ipv6_text_format(ip, buffer, sizeof(buffer)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parses_compressed_and_full_forms);
    RUN_TEST(test_rejects_invalid_text);
    RUN_TEST(test_canonical_form);
    RUN_TEST(test_format_reports_a_small_buffer);

    return UNITY_END();
}
