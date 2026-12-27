/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file test_memory_budget.c
 * @brief Tests for the shared memory budget.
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
