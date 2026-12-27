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
 * @file test_mpsc_queue.c
 * @brief Tests for the multi-producer single-consumer queue.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>

#include "core/concurrency/mpsc_queue.h"
#include "core/concurrency/thread/thread.h"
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

typedef struct queue_item {
    nethernet_mpsc_node node;
    uint32_t producer;
    uint32_t sequence;
} queue_item;

static void test_empty_queue_pops_null(void)
{
    nethernet_mpsc_queue queue;
    nethernet_mpsc_queue_init(&queue);
    TEST_ASSERT_NULL(nethernet_mpsc_queue_pop(&queue));
    TEST_ASSERT_TRUE(nethernet_mpsc_queue_is_empty(&queue));
}

static void test_single_thread_order_is_fifo(void)
{
    nethernet_mpsc_queue queue;
    nethernet_mpsc_queue_init(&queue);
    queue_item items[5];

    for (uint32_t index = 0; index < 5; index++) {
        items[index].sequence = index;
        nethernet_mpsc_queue_push(&queue, &items[index].node);
    }

    TEST_ASSERT_FALSE(nethernet_mpsc_queue_is_empty(&queue));

    for (uint32_t index = 0; index < 5; index++) {
        const queue_item *item = (queue_item *)nethernet_mpsc_queue_pop(&queue);
        TEST_ASSERT_NOT_NULL(item);
        TEST_ASSERT_EQUAL_UINT32(index, item->sequence);
    }

    TEST_ASSERT_NULL(nethernet_mpsc_queue_pop(&queue));
}

static void test_interleaved_push_and_pop(void)
{
    nethernet_mpsc_queue queue;
    nethernet_mpsc_queue_init(&queue);
    queue_item first = {.sequence = 1};
    queue_item second = {.sequence = 2};

    nethernet_mpsc_queue_push(&queue, &first.node);
    TEST_ASSERT_EQUAL_PTR(&first, nethernet_mpsc_queue_pop(&queue));
    TEST_ASSERT_NULL(nethernet_mpsc_queue_pop(&queue));
    nethernet_mpsc_queue_push(&queue, &second.node);
    nethernet_mpsc_queue_push(&queue, &first.node);
    TEST_ASSERT_EQUAL_PTR(&second, nethernet_mpsc_queue_pop(&queue));
    TEST_ASSERT_EQUAL_PTR(&first, nethernet_mpsc_queue_pop(&queue));
    TEST_ASSERT_NULL(nethernet_mpsc_queue_pop(&queue));
}

enum { producer_count = 4, items_per_producer = 50000 };

typedef struct producer_job {
    nethernet_mpsc_queue *queue;
    queue_item *items;
    uint32_t producer;
} producer_job;

static void producer_entry(void *argument)
{
    const producer_job *job = argument;

    for (uint32_t index = 0; index < items_per_producer; index++) {
        job->items[index].producer = job->producer;
        job->items[index].sequence = index;
        nethernet_mpsc_queue_push(job->queue, &job->items[index].node);
    }
}

static queue_item producer_items[producer_count][items_per_producer];

static void test_concurrent_producers_keep_per_producer_order(void)
{
    nethernet_mpsc_queue queue;
    nethernet_mpsc_queue_init(&queue);
    producer_job jobs[producer_count];
    nethernet_thread *threads[producer_count];

    for (uint32_t producer = 0; producer < producer_count; producer++) {
        jobs[producer] = (producer_job){.queue = &queue, .items = producer_items[producer], .producer = producer};
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_thread_start(nethernet_default_allocator(), "producer", producer_entry,
                                                     &jobs[producer], &threads[producer]));
    }

    uint32_t next_expected[producer_count] = {0};
    uint32_t received = 0;

    while (received < producer_count * items_per_producer) {
        const queue_item *item = (queue_item *)nethernet_mpsc_queue_pop(&queue);

        if (item == NULL) {
            continue;
        }

        TEST_ASSERT_LESS_THAN_UINT32(producer_count, item->producer);
        TEST_ASSERT_EQUAL_UINT32(next_expected[item->producer], item->sequence);
        next_expected[item->producer]++;
        received++;
    }

    for (uint32_t producer = 0; producer < producer_count; producer++) {
        nethernet_thread_join(threads[producer]);
    }

    TEST_ASSERT_NULL(nethernet_mpsc_queue_pop(&queue));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_empty_queue_pops_null);
    RUN_TEST(test_single_thread_order_is_fifo);
    RUN_TEST(test_interleaved_push_and_pop);
    RUN_TEST(test_concurrent_producers_keep_per_producer_order);

    return UNITY_END();
}
