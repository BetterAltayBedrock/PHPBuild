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
 * @file test_default_allocator.c
 * @brief Tests for the C library memory provider.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "core/memory/default_allocator.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_blocks_honor_the_requested_alignment(void)
{
    const nethernet_allocator *allocator = nethernet_default_allocator();
    const size_t alignments[] = {1, 2, 8, 16, 64, 256, 4096};

    for (size_t index = 0; index < sizeof(alignments) / sizeof(alignments[0]); index++) {
        uint8_t *block = nethernet_allocate(allocator, 100, alignments[index]);
        TEST_ASSERT_NOT_NULL(block);
        TEST_ASSERT_EQUAL_UINT64(0, (uintptr_t)block % alignments[index]);
        memset(block, 0x7e, 100);
        nethernet_release(allocator, block, 100);
    }
}

static void test_invalid_requests_return_null(void)
{
    const nethernet_allocator *allocator = nethernet_default_allocator();
    TEST_ASSERT_NULL(nethernet_allocate(allocator, 16, 24));
    TEST_ASSERT_NULL(nethernet_allocate(allocator, SIZE_MAX - 8, 16));
}

static void test_zeroed_allocation(void)
{
    const nethernet_allocator *allocator = nethernet_default_allocator();
    uint8_t *block = nethernet_allocate_zeroed(allocator, 64, NETHERNET_DEFAULT_ALIGNMENT);
    TEST_ASSERT_NOT_NULL(block);

    for (size_t index = 0; index < 64; index++) {
        TEST_ASSERT_EQUAL_HEX8(0, block[index]);
    }

    nethernet_release(allocator, block, 64);
}

static void test_release_of_null_is_ignored(void)
{
    nethernet_release(nethernet_default_allocator(), NULL, 0);
}

static void test_validity_check(void)
{
    const nethernet_allocator incomplete = {.allocate = NULL, .release = NULL, .context = NULL};
    TEST_ASSERT_TRUE(nethernet_allocator_is_valid(nethernet_default_allocator()));
    TEST_ASSERT_FALSE(nethernet_allocator_is_valid(&incomplete));
    TEST_ASSERT_FALSE(nethernet_allocator_is_valid(NULL));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_blocks_honor_the_requested_alignment);
    RUN_TEST(test_invalid_requests_return_null);
    RUN_TEST(test_zeroed_allocation);
    RUN_TEST(test_release_of_null_is_ignored);
    RUN_TEST(test_validity_check);

    return UNITY_END();
}
