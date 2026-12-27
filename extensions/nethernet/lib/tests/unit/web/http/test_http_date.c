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
 * @file test_http_date.c
 * @brief Tests of the HTTP date parser and of the calendar conversion behind it.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/encoding/civil_time.h"
#include "web/http/http_date.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static bool parse(const char *text, int64_t *out)
{
    return nethernet_http_date_parse((nethernet_text_view){.data = text, .size = strlen(text)}, out);
}

static void test_the_three_formats(void)
{
    int64_t seconds = 0;
    TEST_ASSERT_TRUE(parse("Sun, 06 Nov 1994 08:49:37 GMT", &seconds));
    TEST_ASSERT_EQUAL_INT64(784111777, seconds);
    seconds = 0;
    TEST_ASSERT_TRUE(parse("Sunday, 06-Nov-94 08:49:37 GMT", &seconds));
    TEST_ASSERT_EQUAL_INT64(784111777, seconds);
    seconds = 0;
    TEST_ASSERT_TRUE(parse("Sun Nov  6 08:49:37 1994", &seconds));
    TEST_ASSERT_EQUAL_INT64(784111777, seconds);
    TEST_ASSERT_TRUE(parse("Sat, 05 Dec 2026 23:59:60 GMT", &seconds));
    TEST_ASSERT_EQUAL_INT64(1796515200, seconds);
    TEST_ASSERT_TRUE(parse("Thu, 29 Feb 2024 00:00:00 GMT", &seconds));
    TEST_ASSERT_EQUAL_INT64(1709164800, seconds);
    TEST_ASSERT_TRUE(parse("Friday, 01-Jan-38 00:00:00 GMT", &seconds));
    TEST_ASSERT_EQUAL_INT64(2145916800, seconds);
    TEST_ASSERT_TRUE(parse("Thu Jan  1 00:00:00 1970", &seconds));
    TEST_ASSERT_EQUAL_INT64(0, seconds);
    TEST_ASSERT_TRUE(parse("thu, 01 jan 1970 00:00:01 gmt", &seconds));
    TEST_ASSERT_EQUAL_INT64(1, seconds);
}

static void test_malformed_dates(void)
{
    static const char *const malformed[] = {
        "",
        "Sun",
        "Sun, 06 Nov 1994 08:49:37",
        "Sun, 06 Nov 1994 08:49:37 PST",
        "Sun, 06 Nov 1994 08:49:37 GMT ",
        "Sun, 6 Nov 1994 08:49:37 GMT",
        "Sun, 06 Foo 1994 08:49:37 GMT",
        "Sun, 31 Feb 1994 08:49:37 GMT",
        "Sun, 06 Nov 1994 24:00:00 GMT",
        "Sun, 06 Nov 1994 08:60:00 GMT",
        "Sun, 06 Nov 1969 08:49:37 GMT",
        "Sun, 06 Nov 1994 08-49-37 GMT",
        "Sun, 06 Nov 19x4 08:49:37 GMT",
        "Sunday, 06-Nov-1994 08:49:37 GMT",
        "Sunday, 06 Nov 94 08:49:37 GMT",
        "Sun Nov 06 08:49:37 94",
        "Sun Nov  6 08:49:37 1994 GMT",
        "1994-11-06T08:49:37Z",
        "Sun, 06 Nov 1994 08:49:37 GMTX",
    };
    int64_t seconds = 7;

    for (size_t index = 0; index < sizeof(malformed) / sizeof(malformed[0]); ++index) {
        TEST_ASSERT_FALSE_MESSAGE(parse(malformed[index], &seconds), malformed[index]);
    }

    TEST_ASSERT_EQUAL_INT64(7, seconds);
    TEST_ASSERT_FALSE(nethernet_http_date_parse((nethernet_text_view){.data = NULL, .size = 0}, &seconds));
}

static void test_civil_time_bounds(void)
{
    int64_t seconds = 0;
    nethernet_civil_time time = {.year = 2000, .month = 2, .day = 29, .hour = 12, .minute = 0, .second = 0};
    TEST_ASSERT_TRUE(nethernet_civil_time_seconds(&time, &seconds));
    TEST_ASSERT_EQUAL_INT64(951825600, seconds);
    time.year = 1900;
    TEST_ASSERT_FALSE(nethernet_civil_time_seconds(&time, &seconds));
    time.year = 2100;
    TEST_ASSERT_FALSE(nethernet_civil_time_seconds(&time, &seconds));
    time = (nethernet_civil_time){.year = 9999, .month = 12, .day = 31, .hour = 23, .minute = 59, .second = 59};
    TEST_ASSERT_TRUE(nethernet_civil_time_seconds(&time, &seconds));
    TEST_ASSERT_EQUAL_INT64(253402300799, seconds);
    time.year = 10000;
    TEST_ASSERT_FALSE(nethernet_civil_time_seconds(&time, &seconds));
    time = (nethernet_civil_time){.year = 2026, .month = 13, .day = 1, .hour = 0, .minute = 0, .second = 0};
    TEST_ASSERT_FALSE(nethernet_civil_time_seconds(&time, &seconds));
    time = (nethernet_civil_time){.year = 2026, .month = 1, .day = 1, .hour = -1, .minute = 0, .second = 0};
    TEST_ASSERT_FALSE(nethernet_civil_time_seconds(&time, &seconds));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_three_formats);
    RUN_TEST(test_malformed_dates);
    RUN_TEST(test_civil_time_bounds);

    return UNITY_END();
}
