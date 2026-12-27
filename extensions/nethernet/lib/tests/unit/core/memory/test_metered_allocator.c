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
 * @file test_metered_allocator.c
 * @brief Tests for the provider adapter that charges allocations to a memory budget.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/memory/allocation.h"
#include "core/memory/metered_allocator.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator backing;
static nethernet_memory_budget budget;
static nethernet_metered_allocator metered;

void setUp(void)
{
    counting_allocator_reset(&counter);
    backing = counting_allocator_interface(&counter);
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

static void test_charges_and_refunds_the_budget(void)
{
    nethernet_memory_budget_init(&budget, 0);
    nethernet_metered_allocator_init(&metered, &backing, &budget);
    const nethernet_allocator *allocator = nethernet_metered_allocator_interface(&metered);

    void *block = nethernet_allocate(allocator, 300, 16);
    TEST_ASSERT_NOT_NULL(block);
    TEST_ASSERT_EQUAL_UINT64(300, nethernet_memory_budget_in_use(&budget));

    nethernet_release(allocator, block, 300);
    TEST_ASSERT_EQUAL_UINT64(0, nethernet_memory_budget_in_use(&budget));
    TEST_ASSERT_EQUAL_UINT64(300, nethernet_memory_budget_peak(&budget));
}

static void test_budget_refusal_never_reaches_the_provider(void)
{
    nethernet_memory_budget_init(&budget, 256);
    nethernet_metered_allocator_init(&metered, &backing, &budget);
    const nethernet_allocator *allocator = nethernet_metered_allocator_interface(&metered);

    TEST_ASSERT_NULL(nethernet_allocate(allocator, 257, 16));
    TEST_ASSERT_EQUAL_size_t(0, counter.total_allocations);
    TEST_ASSERT_EQUAL_UINT64(1, nethernet_memory_budget_refusals(&budget));
}

static void test_provider_failure_refunds_the_reservation(void)
{
    nethernet_memory_budget_init(&budget, 0);
    nethernet_metered_allocator_init(&metered, &backing, &budget);
    const nethernet_allocator *allocator = nethernet_metered_allocator_interface(&metered);
    counter.allowed = 0;

    TEST_ASSERT_NULL(nethernet_allocate(allocator, 64, 16));
    TEST_ASSERT_EQUAL_UINT64(0, nethernet_memory_budget_in_use(&budget));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_charges_and_refunds_the_budget);
    RUN_TEST(test_budget_refusal_never_reaches_the_provider);
    RUN_TEST(test_provider_failure_refunds_the_reservation);

    return UNITY_END();
}
