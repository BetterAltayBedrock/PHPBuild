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
 * @file test_decimal_text.c
 * @brief Tests for decimal number parsing and formatting.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>
#include <string.h>

#include "core/encoding/decimal_text.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static bool parse(const char *text, const uint64_t limit, uint64_t *out_value)
{
    return nethernet_decimal_parse_u64(text, strlen(text), limit, out_value);
}

static void test_parse_accepts_digits_within_the_limit(void)
{
    uint64_t value = 0;
    TEST_ASSERT_TRUE(parse("0", 10, &value));
    TEST_ASSERT_EQUAL_UINT64(0, value);
    TEST_ASSERT_TRUE(parse("65535", 65535, &value));
    TEST_ASSERT_EQUAL_UINT64(65535, value);
    TEST_ASSERT_TRUE(parse("007", 10, &value));
    TEST_ASSERT_EQUAL_UINT64(7, value);
    TEST_ASSERT_TRUE(parse("18446744073709551615", UINT64_MAX, &value));
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, value);
}

static void test_parse_rejects_bad_input(void)
{
    uint64_t value = 99;
    TEST_ASSERT_FALSE(parse("", 10, &value));
    TEST_ASSERT_FALSE(parse("65536", 65535, &value));
    TEST_ASSERT_FALSE(parse("-1", 10, &value));
    TEST_ASSERT_FALSE(parse("+1", 10, &value));
    TEST_ASSERT_FALSE(parse("1 ", 10, &value));
    TEST_ASSERT_FALSE(parse("0x1", 10, &value));
    TEST_ASSERT_FALSE(parse("18446744073709551616", UINT64_MAX, &value));
    TEST_ASSERT_FALSE(parse("99999999999999999999", UINT64_MAX, &value));
    TEST_ASSERT_EQUAL_UINT64(99, value);
}

static void test_format(void)
{
    char buffer[24];
    TEST_ASSERT_EQUAL_size_t(1, nethernet_decimal_format_u64(0, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL_MEMORY("0", buffer, 1);
    TEST_ASSERT_EQUAL_size_t(5, nethernet_decimal_format_u64(19132, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL_MEMORY("19132", buffer, 5);
    TEST_ASSERT_EQUAL_size_t(20, nethernet_decimal_format_u64(UINT64_MAX, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL_MEMORY("18446744073709551615", buffer, 20);
}

static void test_format_reports_a_small_buffer(void)
{
    char buffer[4] = {'#', '#', '#', '#'};
    TEST_ASSERT_EQUAL_size_t(0, nethernet_decimal_format_u64(12345, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL_MEMORY("####", buffer, 4);
    TEST_ASSERT_EQUAL_size_t(4, nethernet_decimal_format_u64(1234, buffer, sizeof(buffer)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_accepts_digits_within_the_limit);
    RUN_TEST(test_parse_rejects_bad_input);
    RUN_TEST(test_format);
    RUN_TEST(test_format_reports_a_small_buffer);

    return UNITY_END();
}
