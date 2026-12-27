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
 * @file test_ipv4_text.c
 * @brief Tests for IPv4 dotted-decimal text.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/address/ipv4_text.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static bool parse(const char *text, uint8_t out_ip[4])
{
    return nethernet_ipv4_text_parse(text, strlen(text), out_ip);
}

static void test_parses_valid_addresses(void)
{
    uint8_t ip[4];
    const uint8_t expected[4] = {192, 0, 2, 7};
    TEST_ASSERT_TRUE(parse("192.0.2.7", ip));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, ip, 4);

    const uint8_t edges[4] = {0, 255, 10, 0};
    TEST_ASSERT_TRUE(parse("0.255.10.0", ip));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(edges, ip, 4);
}

static void test_rejects_invalid_text(void)
{
    uint8_t ip[4];
    const char *invalid[] = {
        "",       "1.2.3",  "1.2.3.4.5", "256.1.1.1", "1.2.3.04", "1..3.4",
        ".1.2.3", "1.2.3.", "1.2.3.a",   " 1.2.3.4",  "1.2.3.4 ", "1.2.3.1000",
    };

    for (size_t index = 0; index < sizeof(invalid) / sizeof(invalid[0]); index++) {
        TEST_ASSERT_FALSE_MESSAGE(parse(invalid[index], ip), invalid[index]);
    }
}

static void test_formats(void)
{
    const uint8_t ip[4] = {255, 0, 2, 17};
    char buffer[16];
    const size_t length = nethernet_ipv4_text_format(ip, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_size_t(10, length);
    TEST_ASSERT_EQUAL_MEMORY("255.0.2.17", buffer, length);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_ipv4_text_format(ip, buffer, 9));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parses_valid_addresses);
    RUN_TEST(test_rejects_invalid_text);
    RUN_TEST(test_formats);

    return UNITY_END();
}
