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
 * @file test_worker.c
 * @brief Tests for workers: cross-thread tasks, timers and the threaded loop.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/concurrency/atomic.h"
#include "core/concurrency/thread/thread.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/worker.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_log_categories categories;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_log_categories_init(&categories, NULL));
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

typedef struct counting_task {
    nethernet_worker_task task;
    nethernet_atomic_u32 *runs;
    nethernet_atomic_u32 *on_worker;
} counting_task;

static void counting_task_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    const counting_task *counted = (counting_task *)task;
    nethernet_atomic_u32_fetch_add(counted->runs, 1);

    if (nethernet_worker_is_current(worker)) {
        nethernet_atomic_u32_fetch_add(counted->on_worker, 1);
    }
}

static void test_runs_posted_tasks_in_order_of_posting(void)
{
    nethernet_worker *worker = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_worker_create(&allocator, &categories, 0, &worker));
    nethernet_atomic_u32 runs;
    nethernet_atomic_u32 on_worker;
    nethernet_atomic_u32_store(&runs, 0);
    nethernet_atomic_u32_store(&on_worker, 0);
    counting_task tasks[3];

    for (int index = 0; index < 3; index++) {
        tasks[index] = (counting_task){.task = {.run = counting_task_run}, .runs = &runs, .on_worker = &on_worker};
        nethernet_worker_post(worker, &tasks[index].task);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_worker_run_once(worker, 1000));
    TEST_ASSERT_EQUAL_UINT32(3, nethernet_atomic_u32_load(&runs));
    TEST_ASSERT_EQUAL_UINT32(3, nethernet_atomic_u32_load(&on_worker));
    TEST_ASSERT_EQUAL_UINT64(3, nethernet_worker_tasks_executed(worker));
    nethernet_worker_destroy(worker);
}

typedef struct timer_probe {
    nethernet_timer timer;
    int fired;
} timer_probe;

static void timer_probe_fire(nethernet_timer *timer, void *context)
{
    (void)timer;
    ((timer_probe *)context)->fired++;
}

static void test_timers_fire_from_run_once(void)
{
    nethernet_worker *worker = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_worker_create(&allocator, &categories, 0, &worker));
    timer_probe probe = {0};
    nethernet_timer_init(&probe.timer, timer_probe_fire, &probe);
    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &probe.timer, nethernet_worker_now_ms(worker) + 30);

    const uint64_t start = nethernet_monotonic_clock_now_ms();

    while (probe.fired == 0 && nethernet_monotonic_clock_now_ms() - start < 2000) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_worker_run_once(worker, 1000));
    }

    TEST_ASSERT_EQUAL_INT(1, probe.fired);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(25, nethernet_monotonic_clock_now_ms() - start);
    nethernet_worker_destroy(worker);
}

typedef struct poster_job {
    nethernet_worker *worker;
    counting_task *tasks;
    int count;
} poster_job;

static void poster_entry(void *argument)
{
    const poster_job *job = argument;

    for (int index = 0; index < job->count; index++) {
        nethernet_worker_post(job->worker, &job->tasks[index].task);
    }
}

static void test_threaded_worker_runs_tasks_from_many_threads(void)
{
    enum { poster_count = 4, tasks_per_poster = 5000 };
    static counting_task tasks[poster_count][tasks_per_poster];
    nethernet_atomic_u32 runs;
    nethernet_atomic_u32 on_worker;
    nethernet_atomic_u32_store(&runs, 0);
    nethernet_atomic_u32_store(&on_worker, 0);

    nethernet_worker *worker = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_worker_create(&allocator, &categories, 1, &worker));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_worker_start(worker));

    poster_job jobs[poster_count];
    nethernet_thread *threads[poster_count];

    for (int poster = 0; poster < poster_count; poster++) {
        for (int index = 0; index < tasks_per_poster; index++) {
            tasks[poster][index] =
                (counting_task){.task = {.run = counting_task_run}, .runs = &runs, .on_worker = &on_worker};
        }

        jobs[poster] = (poster_job){.worker = worker, .tasks = tasks[poster], .count = tasks_per_poster};
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_thread_start(&allocator, "poster", poster_entry, &jobs[poster],
                                                     &threads[poster]));
    }

    for (int poster = 0; poster < poster_count; poster++) {
        nethernet_thread_join(threads[poster]);
    }

    const uint64_t start = nethernet_monotonic_clock_now_ms();

    /* The task counts a run before checking its thread, so both counters are awaited. */
    while ((nethernet_atomic_u32_load(&runs) < poster_count * tasks_per_poster ||
            nethernet_atomic_u32_load(&on_worker) < poster_count * tasks_per_poster) &&
           nethernet_monotonic_clock_now_ms() - start < 5000) {
        nethernet_thread_sleep_ms(1);
    }

    TEST_ASSERT_EQUAL_UINT32(poster_count * tasks_per_poster, nethernet_atomic_u32_load(&runs));
    TEST_ASSERT_EQUAL_UINT32(poster_count * tasks_per_poster, nethernet_atomic_u32_load(&on_worker));
    TEST_ASSERT_FALSE(nethernet_worker_is_current(worker));
    nethernet_worker_stop(worker);
    nethernet_worker_destroy(worker);
}

static void test_create_reports_out_of_memory(void)
{
    nethernet_worker *worker = NULL;
    counter.allowed = 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, nethernet_worker_create(&allocator, &categories, 0, &worker));
    TEST_ASSERT_NULL(worker);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_runs_posted_tasks_in_order_of_posting);
    RUN_TEST(test_timers_fire_from_run_once);
    RUN_TEST(test_threaded_worker_runs_tasks_from_many_threads);
    RUN_TEST(test_create_reports_out_of_memory);

    return UNITY_END();
}
