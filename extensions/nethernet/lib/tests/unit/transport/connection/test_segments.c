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
 * @file test_segments.c
 * @brief Tests for NetherNet message segmentation.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "transport/connection/segment_count.h"
#include "transport/connection/segment_reassembler.h"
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

/* Writes one segment as a peer does: the number of segments that follow it, then its slice of the message. */
static size_t write_segment(const uint8_t *message, const size_t message_size, const size_t payload_size,
                            const uint32_t index, uint8_t *out)
{
    const size_t offset = (size_t)index * payload_size;
    const size_t slice = message_size - offset < payload_size ? message_size - offset : payload_size;

    out[0] = (uint8_t)(nethernet_segment_count(message_size, payload_size) - 1 - index);
    memcpy(out + NETHERNET_SEGMENT_HEADER_SIZE, message + offset, slice);

    return NETHERNET_SEGMENT_HEADER_SIZE + slice;
}

static void test_segment_counts(void)
{
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_segment_count(0, 10));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_segment_count(10, 10));
    TEST_ASSERT_EQUAL_UINT32(2, nethernet_segment_count(11, 10));
    TEST_ASSERT_EQUAL_UINT32(256,
                             nethernet_segment_count(NETHERNET_SEGMENT_MESSAGE_LIMIT, NETHERNET_SEGMENT_PAYLOAD_SIZE));
    TEST_ASSERT_EQUAL_UINT32(0,
                             nethernet_segment_count(NETHERNET_SEGMENT_MESSAGE_LIMIT + 1,
                                                     NETHERNET_SEGMENT_PAYLOAD_SIZE));
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_segment_count(5, 0));
}

static void test_segments_round_trip(void)
{
    static uint8_t message[25];

    for (size_t index = 0; index < sizeof(message); ++index) {
        message[index] = (uint8_t)index;
    }

    nethernet_segment_reassembler reassembler;
    nethernet_segment_reassembler_init(&reassembler, &allocator, 100);
    nethernet_segment_result result;
    uint8_t segment[16];

    for (uint32_t index = 0; index < 3; ++index) {
        const size_t size = write_segment(message, sizeof(message), 10, index, segment);
        TEST_ASSERT_EQUAL_UINT8(2 - index, segment[0]);
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_segment_reassembler_accept(&reassembler, segment, size, &result));
        TEST_ASSERT_EQUAL(index == 2, result.complete);
    }

    TEST_ASSERT_EQUAL_size_t(25, result.message_size);
    TEST_ASSERT_EQUAL_MEMORY(message, result.message, 25);

    const uint8_t whole[] = {0, 'h', 'i'};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_segment_reassembler_accept(&reassembler, whole, 3, &result));
    TEST_ASSERT_TRUE(result.complete);
    TEST_ASSERT_EQUAL_PTR(whole + 1, result.message);
    nethernet_segment_reassembler_release(&reassembler);
}

static void test_segment_errors_reset_the_reassembler(void)
{
    nethernet_segment_reassembler reassembler;
    nethernet_segment_reassembler_init(&reassembler, &allocator, 8);
    nethernet_segment_result result;
    const uint8_t first[] = {2, 'a', 'b'};
    const uint8_t skipped[] = {0, 'c'};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_segment_reassembler_accept(&reassembler, first, 3, &result));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_segment_reassembler_accept(&reassembler, skipped, 2, &result));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_segment_reassembler_accept(&reassembler, first, 0, &result));

    const uint8_t large[] = {1, 1, 2, 3, 4, 5};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_segment_reassembler_accept(&reassembler, large, 6, &result));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE,
                          nethernet_segment_reassembler_accept(&reassembler, (const uint8_t[]){0, 1, 2, 3, 4}, 5,
                                                               &result));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_segment_reassembler_accept(&reassembler, skipped, 2, &result));
    TEST_ASSERT_TRUE(result.complete);
    nethernet_segment_reassembler_release(&reassembler);

    counter.allowed = 0;
    nethernet_segment_reassembler_init(&reassembler, &allocator, 8);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY,
                          nethernet_segment_reassembler_accept(&reassembler, first, 3, &result));
    nethernet_segment_reassembler_release(&reassembler);
}

static void test_first_segment_does_not_reserve_the_whole_message(void)
{
    static uint8_t segment[1 + NETHERNET_SEGMENT_PAYLOAD_SIZE] = {255};
    nethernet_segment_reassembler reassembler;
    nethernet_segment_reassembler_init(&reassembler, &allocator, NETHERNET_SEGMENT_MESSAGE_LIMIT);
    nethernet_segment_result result;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_segment_reassembler_accept(&reassembler, segment, sizeof(segment), &result));
    TEST_ASSERT_FALSE(result.complete);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(4 * NETHERNET_SEGMENT_PAYLOAD_SIZE, counter.live_bytes);
    nethernet_segment_reassembler_release(&reassembler);
}

static void test_large_message_buffer_is_released(void)
{
    enum { message_size = 1024 * 1024 };
    static uint8_t message[message_size];
    static uint8_t segment[1 + NETHERNET_SEGMENT_PAYLOAD_SIZE];

    for (size_t index = 0; index < message_size; ++index) {
        message[index] = (uint8_t)(index * 31 + index / 256);
    }

    nethernet_segment_reassembler reassembler;
    nethernet_segment_reassembler_init(&reassembler, &allocator, NETHERNET_SEGMENT_MESSAGE_LIMIT);
    nethernet_segment_result result = {.complete = false};
    const uint32_t count = nethernet_segment_count(message_size, NETHERNET_SEGMENT_PAYLOAD_SIZE);

    for (uint32_t index = 0; index < count; ++index) {
        const size_t size = write_segment(message, message_size, NETHERNET_SEGMENT_PAYLOAD_SIZE, index, segment);
        TEST_ASSERT_FALSE(result.complete);
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_segment_reassembler_accept(&reassembler, segment, size, &result));
        nethernet_segment_reassembler_trim(&reassembler);

        if (index + 2 == count) {
            TEST_ASSERT_GREATER_THAN_size_t(0, counter.live_bytes);
        }
    }

    TEST_ASSERT_TRUE(result.complete);
    TEST_ASSERT_EQUAL_size_t(message_size, result.message_size);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);

    /* The same message again, this time read before the buffer goes. */
    for (uint32_t index = 0; index < count; ++index) {
        const size_t size = write_segment(message, message_size, NETHERNET_SEGMENT_PAYLOAD_SIZE, index, segment);
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_segment_reassembler_accept(&reassembler, segment, size, &result));
    }

    TEST_ASSERT_TRUE(result.complete);
    TEST_ASSERT_EQUAL_MEMORY(message, result.message, message_size);
    nethernet_segment_reassembler_release(&reassembler);
}

static void test_empty_message_in_two_segments(void)
{
    nethernet_segment_reassembler reassembler;
    nethernet_segment_reassembler_init(&reassembler, &allocator, 100);
    nethernet_segment_result result;
    const uint8_t first = 1;
    const uint8_t last = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_segment_reassembler_accept(&reassembler, &first, 1, &result));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_segment_reassembler_accept(&reassembler, &last, 1, &result));
    TEST_ASSERT_TRUE(result.complete);
    TEST_ASSERT_EQUAL_size_t(0, result.message_size);
    TEST_ASSERT_NOT_NULL(result.message);
    nethernet_segment_reassembler_release(&reassembler);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_segment_counts);
    RUN_TEST(test_segments_round_trip);
    RUN_TEST(test_segment_errors_reset_the_reassembler);
    RUN_TEST(test_first_segment_does_not_reserve_the_whole_message);
    RUN_TEST(test_large_message_buffer_is_released);
    RUN_TEST(test_empty_message_in_two_segments);

    return UNITY_END();
}
