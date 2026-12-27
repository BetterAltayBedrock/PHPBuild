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
 * @file test_crc.c
 * @brief Tests for CRC-32 and CRC-32C against their published check values.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/crc32.h"
#include "core/encoding/crc32c.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_crc32_check_value(void)
{
    TEST_ASSERT_EQUAL_HEX32(0xcbf43926u, nethernet_crc32_compute("123456789", 9));
    TEST_ASSERT_EQUAL_HEX32(0x00000000u, nethernet_crc32_compute(NULL, 0));
}

static void test_crc32c_check_value(void)
{
    TEST_ASSERT_EQUAL_HEX32(0xe3069283u, nethernet_crc32c_compute("123456789", 9));

    /* RFC 3720, B.4: 32 bytes of zeros. */
    const uint8_t zeros[32] = {0};
    TEST_ASSERT_EQUAL_HEX32(0x8a9136aau, nethernet_crc32c_compute(zeros, sizeof(zeros)));
}

/* The definition of the checksum, one bit at a time. */
static uint32_t crc32c_by_bits(const uint8_t *data, const size_t size)
{
    uint32_t state = 0xffffffffu;

    for (size_t index = 0; index < size; index++) {
        state ^= data[index];

        for (int bit = 0; bit < 8; bit++) {
            state = (state & 1u) != 0 ? (state >> 1) ^ 0x82f63b78u : state >> 1;
        }
    }

    return state ^ 0xffffffffu;
}

static void test_crc32c_of_every_length_and_alignment(void)
{
    enum { longest = 2000 };
    static uint8_t data[longest + 8];
    uint32_t random = 1;

    for (size_t index = 0; index < sizeof(data); index++) {
        random = (random * 1103515245u) + 12345u;
        data[index] = (uint8_t)(random >> 16);
    }

    for (size_t size = 0; size <= longest; size++) {
        const uint8_t *start = data + (size % 8);
        TEST_ASSERT_EQUAL_HEX32(crc32c_by_bits(start, size), nethernet_crc32c_compute(start, size));
    }
}

static void test_crc32c_in_parts_matches_one_pass(void)
{
    uint32_t state = nethernet_crc32c_update(NETHERNET_CRC32C_INITIAL, "1234", 4);

    state = nethernet_crc32c_update(state, NULL, 0);
    state = nethernet_crc32c_update(state, "56789", 5);
    TEST_ASSERT_EQUAL_HEX32(0xe3069283u, nethernet_crc32c_finish(state));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc32_check_value);
    RUN_TEST(test_crc32c_check_value);
    RUN_TEST(test_crc32c_of_every_length_and_alignment);
    RUN_TEST(test_crc32c_in_parts_matches_one_pass);

    return UNITY_END();
}
