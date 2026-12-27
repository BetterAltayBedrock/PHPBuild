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
 * @file test_byte_queue.c
 * @brief Tests for the chunked byte queue.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/memory/byte_queue.h"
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
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void drain_into(nethernet_byte_queue *queue, uint8_t *out, const size_t size)
{
    size_t taken = 0;

    while (taken < size) {
        size_t length = 0;
        const uint8_t *front = nethernet_byte_queue_front(queue, &length);
        TEST_ASSERT_NOT_NULL(front);
        TEST_ASSERT_GREATER_THAN_size_t(0, length);
        length = length > size - taken ? size - taken : length;
        memcpy(out + taken, front, length);
        nethernet_byte_queue_consume(queue, length);
        taken += length;
    }
}

static void test_empty_queue(void)
{
    nethernet_byte_queue queue;
    nethernet_byte_queue_init(&queue, &allocator, 1024);
    size_t length = 99;
    TEST_ASSERT_NULL(nethernet_byte_queue_front(&queue, &length));
    TEST_ASSERT_EQUAL_size_t(0, length);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_byte_queue_size(&queue));
    nethernet_byte_queue_dispose(&queue);
}

static void test_preserves_order_across_chunks(void)
{
    nethernet_byte_queue queue;
    nethernet_byte_queue_init(&queue, &allocator, 0);
    static uint8_t input[50000];
    static uint8_t output[50000];

    for (size_t index = 0; index < sizeof(input); index++) {
        input[index] = (uint8_t)((index * 7) + 3);
    }

    size_t offset = 0;
    size_t step = 1;

    while (offset < sizeof(input)) {
        const size_t length = step > sizeof(input) - offset ? sizeof(input) - offset : step;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_byte_queue_push(&queue, input + offset, length));
        offset += length;
        step = (step * 3) + 1;
    }

    TEST_ASSERT_EQUAL_size_t(sizeof(input), nethernet_byte_queue_size(&queue));
    drain_into(&queue, output, sizeof(output));
    TEST_ASSERT_EQUAL_MEMORY(input, output, sizeof(input));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_byte_queue_size(&queue));
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    nethernet_byte_queue_dispose(&queue);
}

static void test_small_pushes_share_a_chunk(void)
{
    nethernet_byte_queue queue;
    nethernet_byte_queue_init(&queue, &allocator, 0);

    for (int index = 0; index < 100; index++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_byte_queue_push(&queue, "abcd", 4));
    }

    TEST_ASSERT_EQUAL_size_t(1, counter.live_blocks);
    size_t length = 0;
    nethernet_byte_queue_front(&queue, &length);
    TEST_ASSERT_EQUAL_size_t(400, length);
    nethernet_byte_queue_dispose(&queue);
}

static void test_limit_refuses_without_partial_push(void)
{
    nethernet_byte_queue queue;
    nethernet_byte_queue_init(&queue, &allocator, 10);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_byte_queue_push(&queue, "0123456789", 10));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK, nethernet_byte_queue_push(&queue, "x", 1));
    TEST_ASSERT_EQUAL_size_t(10, nethernet_byte_queue_size(&queue));
    nethernet_byte_queue_consume(&queue, 4);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_byte_queue_push(&queue, "abcd", 4));
    nethernet_byte_queue_dispose(&queue);
}

static void test_out_of_memory_leaves_the_queue_intact(void)
{
    nethernet_byte_queue queue;
    nethernet_byte_queue_init(&queue, &allocator, 0);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_byte_queue_push(&queue, "abc", 3));
    counter.allowed = counter.total_allocations;

    static uint8_t big[20000];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, nethernet_byte_queue_push(&queue, big, sizeof(big)));
    TEST_ASSERT_EQUAL_size_t(3, nethernet_byte_queue_size(&queue));
    nethernet_byte_queue_dispose(&queue);
}

static void test_consume_more_than_queued_empties(void)
{
    nethernet_byte_queue queue;
    nethernet_byte_queue_init(&queue, &allocator, 0);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_byte_queue_push(&queue, "abc", 3));
    nethernet_byte_queue_consume(&queue, 100);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_byte_queue_size(&queue));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_byte_queue_push(&queue, NULL, 0));
    nethernet_byte_queue_dispose(&queue);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_empty_queue);
    RUN_TEST(test_preserves_order_across_chunks);
    RUN_TEST(test_small_pushes_share_a_chunk);
    RUN_TEST(test_limit_refuses_without_partial_push);
    RUN_TEST(test_out_of_memory_leaves_the_queue_intact);
    RUN_TEST(test_consume_more_than_queued_empties);

    return UNITY_END();
}
