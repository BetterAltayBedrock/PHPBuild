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
 * @file test_text_copy.c
 * @brief Tests of the bounded string copies.
 */

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "security/crypto/text_copy.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void test_copies_are_terminated_and_released_whole(void)
{
    char *copy = (char *)&counter;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_text_duplicate(&allocator, NULL, 16, &copy));
    TEST_ASSERT_NULL(copy);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_text_duplicate(&allocator, "", 16, &copy));
    TEST_ASSERT_EQUAL_STRING("", copy);
    TEST_ASSERT_EQUAL_size_t(1, counter.live_bytes);
    nethernet_text_release(&allocator, copy);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_text_duplicate(&allocator, "relay.example", 13, &copy));
    TEST_ASSERT_EQUAL_STRING("relay.example", copy);
    TEST_ASSERT_EQUAL_size_t(14, counter.live_bytes);
    nethernet_text_release(&allocator, copy);
    nethernet_text_release(&allocator, NULL);
}

static void test_longer_strings_are_refused(void)
{
    char *copy = (char *)&counter;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_text_duplicate(&allocator, "relay.example", 12, &copy));
    TEST_ASSERT_NULL(copy);

    static char large[NETHERNET_PEM_TEXT_LIMIT + 2];
    memset(large, 'a', sizeof(large) - 1);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_text_duplicate(&allocator, large, sizeof(large), &copy));
    large[NETHERNET_PEM_TEXT_LIMIT] = '\0';
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_text_duplicate(&allocator, large, sizeof(large), &copy));
    TEST_ASSERT_EQUAL_size_t(NETHERNET_PEM_TEXT_LIMIT + 1u, counter.live_bytes);
    nethernet_text_release(&allocator, copy);
}

static void test_memory_failure(void)
{
    char *copy = (char *)&counter;
    counter.allowed = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, nethernet_text_duplicate(&allocator, "text", 16, &copy));
    TEST_ASSERT_NULL(copy);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_copies_are_terminated_and_released_whole);
    RUN_TEST(test_longer_strings_are_refused);
    RUN_TEST(test_memory_failure);

    return UNITY_END();
}
