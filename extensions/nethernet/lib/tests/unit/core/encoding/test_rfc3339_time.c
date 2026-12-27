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
 * @file test_rfc3339_time.c
 * @brief Tests of the time stamps of the Xbox and Minecraft services.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/encoding/rfc3339_time.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void expect_seconds(const int64_t seconds, const char *text)
{
    int64_t parsed = -1;
    TEST_ASSERT_TRUE_MESSAGE(nethernet_rfc3339_time_parse(text, strlen(text), &parsed), text);
    TEST_ASSERT_EQUAL_INT64_MESSAGE(seconds, parsed, text);
}

static void expect_refused(const char *text)
{
    int64_t parsed = -1;
    TEST_ASSERT_FALSE_MESSAGE(nethernet_rfc3339_time_parse(text, strlen(text), &parsed), text);
}

static void test_accepted_times(void)
{
    expect_seconds(0, "1970-01-01T00:00:00Z");
    expect_seconds(1767225600, "2026-01-01T00:00:00Z");
    expect_seconds(1767225600, "2026-01-01t00:00:00z");
    /* A leap second counts as the first second of the next day. */
    expect_seconds(1709251200, "2024-02-29T23:59:60Z");
    expect_seconds(1767205800, "2026-01-01T00:00:00.1234567+05:30");
    expect_seconds(1767243600, "2026-01-01T00:00:00-05:00");
}

static void test_refused_times(void)
{
    expect_refused("");
    expect_refused("2025-02-29T00:00:00Z");
    expect_refused("2026-13-01T00:00:00Z");
    expect_refused("2026-01-01T24:00:00Z");
    expect_refused("1969-12-31T23:59:59Z");
    /* The zone is required. */
    expect_refused("2026-01-01T00:00:00");
    expect_refused("2026-01-01T00:00:00.5");
    expect_refused("2026-01-01T00:00:00+0530");
    expect_refused("2026-01-01T00:00:00+24:00");
    expect_refused("2026-01-01T00:00:00Z ");
}

/* The text does not end with a terminator where its size says it ends. */
static void test_reads_no_further_than_the_size(void)
{
    int64_t parsed = -1;
    TEST_ASSERT_FALSE(nethernet_rfc3339_time_parse("2026-01-01T00:00:00Z", 19, &parsed));
    TEST_ASSERT_TRUE(nethernet_rfc3339_time_parse("2026-01-01T00:00:00Z9", 20, &parsed));
    TEST_ASSERT_EQUAL_INT64(1767225600, parsed);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_accepted_times);
    RUN_TEST(test_refused_times);
    RUN_TEST(test_reads_no_further_than_the_size);

    return UNITY_END();
}
