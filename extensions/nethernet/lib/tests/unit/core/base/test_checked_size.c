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
 * @file test_checked_size.c
 * @brief Tests for overflow-checked size arithmetic.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>

#include "core/base/checked_size.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_add(void)
{
    size_t result = 0;
    TEST_ASSERT_TRUE(nethernet_size_add(2, 3, &result));
    TEST_ASSERT_EQUAL_size_t(5, result);
    TEST_ASSERT_TRUE(nethernet_size_add(SIZE_MAX - 1, 1, &result));
    TEST_ASSERT_EQUAL_size_t(SIZE_MAX, result);
    TEST_ASSERT_FALSE(nethernet_size_add(SIZE_MAX, 1, &result));
}

static void test_multiply(void)
{
    size_t result = 0;
    TEST_ASSERT_TRUE(nethernet_size_multiply(0, SIZE_MAX, &result));
    TEST_ASSERT_EQUAL_size_t(0, result);
    TEST_ASSERT_TRUE(nethernet_size_multiply(1000, 1000, &result));
    TEST_ASSERT_EQUAL_size_t(1000000, result);
    TEST_ASSERT_FALSE(nethernet_size_multiply(SIZE_MAX / 2 + 1, 2, &result));
}

static void test_align_up(void)
{
    size_t result = 0;
    TEST_ASSERT_TRUE(nethernet_size_align_up(0, 16, &result));
    TEST_ASSERT_EQUAL_size_t(0, result);
    TEST_ASSERT_TRUE(nethernet_size_align_up(17, 16, &result));
    TEST_ASSERT_EQUAL_size_t(32, result);
    TEST_ASSERT_TRUE(nethernet_size_align_up(32, 16, &result));
    TEST_ASSERT_EQUAL_size_t(32, result);
    TEST_ASSERT_FALSE(nethernet_size_align_up(SIZE_MAX - 3, 16, &result));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_add);
    RUN_TEST(test_multiply);
    RUN_TEST(test_align_up);

    return UNITY_END();
}
