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
 * @file test_memory_budget.c
 * @brief Tests for the shared memory budget.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>

#include "core/memory/memory_budget.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_unlimited_budget_tracks_use_and_peak(void)
{
    nethernet_memory_budget budget;
    nethernet_memory_budget_init(&budget, 0);

    TEST_ASSERT_TRUE(nethernet_memory_budget_reserve(&budget, 100));
    TEST_ASSERT_TRUE(nethernet_memory_budget_reserve(&budget, 50));
    nethernet_memory_budget_release(&budget, 120);
    TEST_ASSERT_EQUAL_UINT64(30, nethernet_memory_budget_in_use(&budget));
    TEST_ASSERT_EQUAL_UINT64(150, nethernet_memory_budget_peak(&budget));
    TEST_ASSERT_EQUAL_UINT64(0, nethernet_memory_budget_refusals(&budget));
}

static void test_limit_refuses_and_counts(void)
{
    nethernet_memory_budget budget;
    nethernet_memory_budget_init(&budget, 1000);

    TEST_ASSERT_TRUE(nethernet_memory_budget_reserve(&budget, 1000));
    TEST_ASSERT_FALSE(nethernet_memory_budget_reserve(&budget, 1));
    TEST_ASSERT_EQUAL_UINT64(1, nethernet_memory_budget_refusals(&budget));
    nethernet_memory_budget_release(&budget, 1);
    TEST_ASSERT_TRUE(nethernet_memory_budget_reserve(&budget, 1));
    TEST_ASSERT_EQUAL_UINT64(1000, nethernet_memory_budget_in_use(&budget));
}

static void test_reservation_overflow_is_refused(void)
{
    nethernet_memory_budget budget;
    nethernet_memory_budget_init(&budget, 0);

    TEST_ASSERT_TRUE(nethernet_memory_budget_reserve(&budget, UINT64_MAX - 1));
    TEST_ASSERT_FALSE(nethernet_memory_budget_reserve(&budget, 2));
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX - 1, nethernet_memory_budget_in_use(&budget));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_unlimited_budget_tracks_use_and_peak);
    RUN_TEST(test_limit_refuses_and_counts);
    RUN_TEST(test_reservation_overflow_is_refused);

    return UNITY_END();
}
