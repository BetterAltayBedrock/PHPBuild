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
 * @file test_status_name.c
 * @brief Tests for nethernet_status_name.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/status.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_every_status_has_a_distinct_name(void)
{
    for (int status = 0; status < NETHERNET_STATUS_COUNT; status++) {
        const char *name = nethernet_status_name((nethernet_status)status);
        TEST_ASSERT_NOT_NULL(name);
        TEST_ASSERT_NOT_EQUAL_INT(0, strcmp(name, "unknown"));

        for (int other = 0; other < status; other++) {
            TEST_ASSERT_NOT_EQUAL_INT(0, strcmp(name, nethernet_status_name((nethernet_status)other)));
        }
    }
}

static void test_known_names(void)
{
    TEST_ASSERT_EQUAL_STRING("ok", nethernet_status_name(NETHERNET_STATUS_OK));
    TEST_ASSERT_EQUAL_STRING("would_block", nethernet_status_name(NETHERNET_STATUS_WOULD_BLOCK));
    TEST_ASSERT_EQUAL_STRING("system_failure", nethernet_status_name(NETHERNET_STATUS_SYSTEM_FAILURE));
    TEST_ASSERT_EQUAL_STRING("not_found", nethernet_status_name(NETHERNET_STATUS_NOT_FOUND));
}

static void test_values_outside_the_enumeration_are_unknown(void)
{
    TEST_ASSERT_EQUAL_STRING("unknown", nethernet_status_name(NETHERNET_STATUS_COUNT));
    TEST_ASSERT_EQUAL_STRING("unknown", nethernet_status_name((nethernet_status)-1));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_every_status_has_a_distinct_name);
    RUN_TEST(test_known_names);
    RUN_TEST(test_values_outside_the_enumeration_are_unknown);

    return UNITY_END();
}
