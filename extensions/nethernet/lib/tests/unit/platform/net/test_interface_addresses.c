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
 * @file test_interface_addresses.c
 * @brief Tests for the interface address enumeration.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/net/interface_addresses/interface_addresses.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_lists_usable_addresses(void)
{
    nethernet_address addresses[16];
    size_t count = 99;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_interface_addresses_list(NETHERNET_ADDRESS_UNSPECIFIED, addresses, 16, &count));
    TEST_ASSERT_LESS_OR_EQUAL_size_t(16, count);

    for (size_t index = 0; index < count; ++index) {
        TEST_ASSERT_EQUAL_UINT16(0, addresses[index].port);
        TEST_ASSERT_TRUE(addresses[index].family == NETHERNET_ADDRESS_IPV4 ||
                         addresses[index].family == NETHERNET_ADDRESS_IPV6);

        if (addresses[index].family == NETHERNET_ADDRESS_IPV4) {
            TEST_ASSERT_NOT_EQUAL(127, addresses[index].ip[0]);
        }
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_interface_addresses_list(NETHERNET_ADDRESS_IPV4, addresses, 0, &count));
    TEST_ASSERT_EQUAL_size_t(0, count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_lists_usable_addresses);

    return UNITY_END();
}
