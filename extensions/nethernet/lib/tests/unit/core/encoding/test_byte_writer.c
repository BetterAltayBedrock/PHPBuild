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
 * @file test_byte_writer.c
 * @brief Tests for the bounds-checked byte writer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/encoding/byte_writer.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_writes_both_byte_orders(void)
{
    uint8_t buffer[32];
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, buffer, sizeof(buffer));

    nethernet_byte_writer_u8(&writer, 0x01);
    nethernet_byte_writer_u16be(&writer, 0x0203);
    nethernet_byte_writer_u32be(&writer, 0x04050607);
    nethernet_byte_writer_u64be(&writer, 0x08090a0b0c0d0e0full);
    nethernet_byte_writer_u16le(&writer, 0x0201);
    nethernet_byte_writer_u32le(&writer, 0x06050403);
    nethernet_byte_writer_u64le(&writer, 0x0e0d0c0b0a090807ull);

    const uint8_t expected[] = {
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e,
    };
    TEST_ASSERT_FALSE(nethernet_byte_writer_failed(&writer));
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), nethernet_byte_writer_size(&writer));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buffer, sizeof(expected));
}

static void test_bytes_and_fill(void)
{
    uint8_t buffer[8];
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, buffer, sizeof(buffer));

    nethernet_byte_writer_bytes(&writer, "ab", 2);
    nethernet_byte_writer_fill(&writer, 0xee, 3);

    const uint8_t expected[] = {'a', 'b', 0xee, 0xee, 0xee};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buffer, sizeof(expected));
    TEST_ASSERT_EQUAL_size_t(3, nethernet_byte_writer_remaining(&writer));
}

static void test_overflow_fails_without_writing(void)
{
    uint8_t buffer[4];
    memset(buffer, 0xcc, sizeof(buffer));
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, buffer, 3);

    nethernet_byte_writer_u16be(&writer, 0x1122);
    nethernet_byte_writer_u16be(&writer, 0x3344);
    TEST_ASSERT_TRUE(nethernet_byte_writer_failed(&writer));
    TEST_ASSERT_EQUAL_size_t(2, nethernet_byte_writer_size(&writer));
    TEST_ASSERT_EQUAL_HEX8(0xcc, buffer[2]);
    TEST_ASSERT_EQUAL_HEX8(0xcc, buffer[3]);

    nethernet_byte_writer_u8(&writer, 0x55);
    TEST_ASSERT_EQUAL_HEX8(0xcc, buffer[2]);
}

static void test_huge_requests_fail(void)
{
    uint8_t buffer[4];
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, buffer, sizeof(buffer));

    nethernet_byte_writer_fill(&writer, 0, SIZE_MAX);
    TEST_ASSERT_TRUE(nethernet_byte_writer_failed(&writer));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_writes_both_byte_orders);
    RUN_TEST(test_bytes_and_fill);
    RUN_TEST(test_overflow_fails_without_writing);
    RUN_TEST(test_huge_requests_fail);

    return UNITY_END();
}
