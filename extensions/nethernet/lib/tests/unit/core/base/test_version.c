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
 * @file test_version.c
 * @brief Tests for the run-time version functions.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/version.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_number_matches_the_header(void)
{
    TEST_ASSERT_EQUAL_HEX32(NETHERNET_VERSION_NUMBER, nethernet_version_number());
    TEST_ASSERT_EQUAL_HEX32(0x00010000u, nethernet_version_number());
}

static void test_text_matches_the_header(void)
{
    TEST_ASSERT_EQUAL_STRING("0.1.0", nethernet_version_text());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_number_matches_the_header);
    RUN_TEST(test_text_matches_the_header);

    return UNITY_END();
}
