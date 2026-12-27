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
 * @file test_thread.c
 * @brief Tests for platform threads.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/concurrency/atomic.h"
#include "core/concurrency/thread/thread.h"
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
}

typedef struct thread_probe {
    nethernet_atomic_u32 ran;
    nethernet_atomic_u64 thread_id;
} thread_probe;

static void thread_probe_entry(void *argument)
{
    thread_probe *probe = argument;
    nethernet_atomic_u64_store(&probe->thread_id, nethernet_thread_current_id());
    nethernet_atomic_u32_store(&probe->ran, 1);
}

static void test_runs_the_entry_and_joins(void)
{
    thread_probe probe;
    nethernet_atomic_u32_store(&probe.ran, 0);
    nethernet_atomic_u64_store(&probe.thread_id, 0);

    nethernet_thread *thread = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_thread_start(&allocator, "nethernet-test", thread_probe_entry, &probe, &thread));
    TEST_ASSERT_NOT_NULL(thread);
    nethernet_thread_join(thread);

    TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&probe.ran));
    TEST_ASSERT_NOT_EQUAL_UINT64(nethernet_thread_current_id(), nethernet_atomic_u64_load(&probe.thread_id));
}

static void test_many_threads_run_concurrently(void)
{
    enum { thread_count = 8 };
    thread_probe probes[thread_count];
    nethernet_thread *threads[thread_count];

    for (int index = 0; index < thread_count; index++) {
        nethernet_atomic_u32_store(&probes[index].ran, 0);
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_thread_start(&allocator, "a-name-longer-than-fifteen-chars", thread_probe_entry,
                                                     &probes[index], &threads[index]));
    }

    for (int index = 0; index < thread_count; index++) {
        nethernet_thread_join(threads[index]);
        TEST_ASSERT_EQUAL_UINT32(1, nethernet_atomic_u32_load(&probes[index].ran));
    }
}

static void test_rejects_invalid_arguments(void)
{
    nethernet_thread *thread = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_thread_start(&allocator, "x", NULL, NULL, &thread));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_thread_start(NULL, "x", thread_probe_entry, NULL, &thread));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_thread_start(&allocator, "x", thread_probe_entry, NULL, NULL));
}

static void test_reports_out_of_memory(void)
{
    counter.allowed = 0;
    nethernet_thread *thread = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY,
                          nethernet_thread_start(&allocator, "x", thread_probe_entry, NULL, &thread));
    TEST_ASSERT_NULL(thread);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_runs_the_entry_and_joins);
    RUN_TEST(test_many_threads_run_concurrently);
    RUN_TEST(test_rejects_invalid_arguments);
    RUN_TEST(test_reports_out_of_memory);

    return UNITY_END();
}
