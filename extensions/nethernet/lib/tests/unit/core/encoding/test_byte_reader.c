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
 * @file test_byte_reader.c
 * @brief Tests for the bounds-checked byte reader.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/byte_reader.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static const uint8_t sample[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b};

static void test_reads_big_endian_values(void)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, sample, sizeof(sample));

    TEST_ASSERT_EQUAL_HEX8(0x01, nethernet_byte_reader_u8(&reader));
    TEST_ASSERT_EQUAL_HEX16(0x0203, nethernet_byte_reader_u16be(&reader));
    TEST_ASSERT_EQUAL_HEX32(0x04050607, nethernet_byte_reader_u32be(&reader));
    TEST_ASSERT_EQUAL_size_t(4, nethernet_byte_reader_remaining(&reader));
    TEST_ASSERT_FALSE(nethernet_byte_reader_failed(&reader));
}

static void test_reads_little_endian_values(void)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, sample, sizeof(sample));

    TEST_ASSERT_EQUAL_HEX16(0x0201, nethernet_byte_reader_u16le(&reader));
    TEST_ASSERT_EQUAL_HEX32(0x06050403, nethernet_byte_reader_u32le(&reader));
    nethernet_byte_reader_init(&reader, sample, sizeof(sample));
    TEST_ASSERT_EQUAL_HEX64(0x0807060504030201ull, nethernet_byte_reader_u64le(&reader));
    nethernet_byte_reader_init(&reader, sample, sizeof(sample));
    TEST_ASSERT_EQUAL_HEX64(0x0102030405060708ull, nethernet_byte_reader_u64be(&reader));
}

static void test_bytes_and_skip(void)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, sample, sizeof(sample));

    nethernet_byte_reader_skip(&reader, 2);
    const uint8_t *view = nethernet_byte_reader_bytes(&reader, 3);
    TEST_ASSERT_EQUAL_PTR(sample + 2, view);
    TEST_ASSERT_EQUAL_size_t(sizeof(sample) - 5, nethernet_byte_reader_remaining(&reader));
}

static void test_overrun_fails_and_stays_failed(void)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, sample, 3);

    TEST_ASSERT_EQUAL_HEX16(0x0102, nethernet_byte_reader_u16be(&reader));
    TEST_ASSERT_EQUAL_HEX32(0, nethernet_byte_reader_u32be(&reader));
    TEST_ASSERT_TRUE(nethernet_byte_reader_failed(&reader));
    TEST_ASSERT_EQUAL_HEX8(0, nethernet_byte_reader_u8(&reader));
    TEST_ASSERT_NULL(nethernet_byte_reader_bytes(&reader, 0));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_byte_reader_remaining(&reader));
}

static void test_bytes_beyond_the_end_fail(void)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, sample, sizeof(sample));

    TEST_ASSERT_NULL(nethernet_byte_reader_bytes(&reader, sizeof(sample) + 1));
    TEST_ASSERT_TRUE(nethernet_byte_reader_failed(&reader));

    nethernet_byte_reader_init(&reader, sample, sizeof(sample));
    nethernet_byte_reader_skip(&reader, SIZE_MAX);
    TEST_ASSERT_TRUE(nethernet_byte_reader_failed(&reader));
}

static void test_empty_input(void)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, NULL, 0);

    TEST_ASSERT_EQUAL_size_t(0, nethernet_byte_reader_remaining(&reader));
    TEST_ASSERT_NOT_NULL(nethernet_byte_reader_bytes(&reader, 0));
    TEST_ASSERT_FALSE(nethernet_byte_reader_failed(&reader));
    nethernet_byte_reader_u8(&reader);
    TEST_ASSERT_TRUE(nethernet_byte_reader_failed(&reader));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_reads_big_endian_values);
    RUN_TEST(test_reads_little_endian_values);
    RUN_TEST(test_bytes_and_skip);
    RUN_TEST(test_overrun_fails_and_stays_failed);
    RUN_TEST(test_bytes_beyond_the_end_fail);
    RUN_TEST(test_empty_input);

    return UNITY_END();
}
