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
 * @file test_event_loop.c
 * @brief Tests for the event loop: waiting, waking and deferred release.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/concurrency/thread/thread.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/event_loop/event_loop.h"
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

static void test_wait_with_zero_timeout_returns_at_once(void)
{
    nethernet_event_loop *loop = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));

    const uint64_t start = nethernet_monotonic_clock_now_ms();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 0));
    TEST_ASSERT_LESS_THAN_UINT64(100, nethernet_monotonic_clock_now_ms() - start);

    nethernet_event_loop_destroy(loop);
}

static void test_wait_honors_the_timeout(void)
{
    nethernet_event_loop *loop = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));

    const uint64_t start = nethernet_monotonic_clock_now_ms();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 60));
    const uint64_t elapsed = nethernet_monotonic_clock_now_ms() - start;
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(50, elapsed);
    TEST_ASSERT_LESS_THAN_UINT64(1000, elapsed);

    nethernet_event_loop_destroy(loop);
}

typedef struct waker_job {
    nethernet_event_loop *loop;
} waker_job;

static void waker_entry(void *argument)
{
    const waker_job *job = argument;
    const uint64_t start = nethernet_monotonic_clock_now_ms();

    while (nethernet_monotonic_clock_now_ms() - start < 30) {
        nethernet_thread_sleep_ms(1);
    }

    nethernet_event_loop_wake(job->loop);
}

static void test_wake_interrupts_a_wait_from_another_thread(void)
{
    nethernet_event_loop *loop = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));
    waker_job job = {.loop = loop};
    nethernet_thread *thread = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_thread_start(&allocator, "waker", waker_entry, &job, &thread));

    const uint64_t start = nethernet_monotonic_clock_now_ms();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 10000));
    TEST_ASSERT_LESS_THAN_UINT64(5000, nethernet_monotonic_clock_now_ms() - start);

    nethernet_thread_join(thread);
    nethernet_event_loop_destroy(loop);
}

static void test_repeated_wakes_are_coalesced(void)
{
    nethernet_event_loop *loop = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));

    for (int index = 0; index < 1000; index++) {
        nethernet_event_loop_wake(loop);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 1000));
    const uint64_t start = nethernet_monotonic_clock_now_ms();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 50));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(40, nethernet_monotonic_clock_now_ms() - start);

    nethernet_event_loop_destroy(loop);
}

typedef struct retired_object {
    nethernet_event_loop_retirement retirement;
    int *released;
} retired_object;

static void retired_object_release(nethernet_event_loop_retirement *retirement)
{
    const retired_object *object = (retired_object *)retirement;
    (*object->released)++;
}

static void test_retired_objects_are_released_after_the_wait_round(void)
{
    nethernet_event_loop *loop = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));
    int released = 0;
    retired_object first = {.retirement = {.release = retired_object_release}, .released = &released};
    retired_object second = {.retirement = {.release = retired_object_release}, .released = &released};

    nethernet_event_loop_retire(loop, &first.retirement);
    nethernet_event_loop_retire(loop, &second.retirement);
    TEST_ASSERT_EQUAL_INT(0, released);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_wait(loop, 0));
    TEST_ASSERT_EQUAL_INT(2, released);

    nethernet_event_loop_retire(loop, &first.retirement);
    nethernet_event_loop_destroy(loop);
    TEST_ASSERT_EQUAL_INT(3, released);
}

static void test_create_reports_out_of_memory(void)
{
    counter.allowed = 0;
    nethernet_event_loop *loop = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, nethernet_event_loop_create(&allocator, &loop));
    TEST_ASSERT_NULL(loop);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_event_loop_create(NULL, &loop));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wait_with_zero_timeout_returns_at_once);
    RUN_TEST(test_wait_honors_the_timeout);
    RUN_TEST(test_wake_interrupts_a_wait_from_another_thread);
    RUN_TEST(test_repeated_wakes_are_coalesced);
    RUN_TEST(test_retired_objects_are_released_after_the_wait_round);
    RUN_TEST(test_create_reports_out_of_memory);

    return UNITY_END();
}
