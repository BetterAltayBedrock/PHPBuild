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
 * @file test_version.c
 * @brief Tests for the run-time version functions.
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
