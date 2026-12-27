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
 * @file test_runtime.c
 * @brief Tests for the public runtime API.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/log/logger.h"
#include "nethernet/runtime.h"
#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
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

static void test_config_defaults(void)
{
    nethernet_runtime_config config;
    memset(&config, 0xff, sizeof(config));
    nethernet_runtime_config_init(&config);

    TEST_ASSERT_EQUAL_UINT32(0, config.worker_count);
    TEST_ASSERT_EQUAL_UINT64(0, config.memory_budget_bytes);
    TEST_ASSERT_NULL(config.allocator);
    TEST_ASSERT_NULL(config.logger);
}

static void test_caller_driven_runtime(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;

    nethernet_runtime *runtime = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 0));
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_runtime_loop_count(runtime));
    TEST_ASSERT_NOT_NULL(nethernet_runtime_worker_at(runtime, 0));
    TEST_ASSERT_NULL(nethernet_runtime_worker_at(runtime, 1));

    nethernet_runtime_metrics metrics;
    nethernet_runtime_read_metrics(runtime, &metrics);
    TEST_ASSERT_EQUAL_UINT32(0, metrics.worker_count);
    TEST_ASSERT_GREATER_THAN_UINT64(0, metrics.memory_in_use_bytes);
    TEST_ASSERT_EQUAL_UINT64(counter.live_bytes, metrics.memory_in_use_bytes);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(metrics.memory_in_use_bytes, metrics.memory_peak_bytes);

    nethernet_runtime_destroy(runtime);
    nethernet_runtime_destroy(NULL);
}

static void test_threaded_runtime(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    config.worker_count = 4;

    nethernet_runtime *runtime = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, nethernet_runtime_poll(runtime, 0));
    TEST_ASSERT_EQUAL_UINT32(4, nethernet_runtime_loop_count(runtime));

    nethernet_runtime_metrics metrics;
    nethernet_runtime_read_metrics(runtime, &metrics);
    TEST_ASSERT_EQUAL_UINT32(4, metrics.worker_count);
    nethernet_runtime_destroy(runtime);
}

static void test_memory_budget_is_enforced(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    config.memory_budget_bytes = 256;

    nethernet_runtime *runtime = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_NULL(runtime);
}

static void test_provider_failure_at_every_step_is_clean(void)
{
    for (size_t allowed = 0; allowed < 64; allowed++) {
        counting_allocator_reset(&counter);
        counter.allowed = allowed;
        nethernet_runtime_config config;
        nethernet_runtime_config_init(&config);
        config.allocator = &allocator;
        config.worker_count = 2;

        nethernet_runtime *runtime = NULL;
        const nethernet_status status = nethernet_runtime_create(&config, &runtime);

        if (status == NETHERNET_STATUS_OK) {
            nethernet_runtime_destroy(runtime);

            break;
        }

        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, status);
        TEST_ASSERT_NULL(runtime);
        TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    }
}

static void count_records(void *user, const nethernet_log_category *category, const nethernet_log_entry *entry)
{
    (void)entry;

    if (category->name.size == 11U && memcmp(category->name.data, "net.runtime", 11U) == 0) {
        (*(int *)user)++;
    }
}

static void test_the_runtime_writes_to_the_logger_of_the_application(void)
{
    int count = 0;
    nethernet_log_logger logger;
    nethernet_runtime_config config;
    nethernet_runtime *runtime = NULL;

    nethernet_log_logger_init(&logger, NETHERNET_LOG_LEVEL_TRACE, count_records, &count);
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    config.logger = &logger;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(1, count);
    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_EQUAL_INT(2, count);
}

static void test_a_logger_without_room_for_the_categories_is_refused(void)
{
    int count = 0;
    nethernet_log_logger logger;
    nethernet_runtime_config config;
    nethernet_runtime *runtime = NULL;

    nethernet_log_logger_init(&logger, NETHERNET_LOG_LEVEL_TRACE, count_records, &count);
    logger.category_count = NETHERNET_LOG_CATEGORY_LIMIT - 2U;
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    config.logger = &logger;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_NULL(runtime);
}

static void test_rejects_invalid_configuration(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    nethernet_runtime *runtime = NULL;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_runtime_create(NULL, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_runtime_create(&config, NULL));

    config.worker_count = NETHERNET_RUNTIME_WORKER_LIMIT + 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_runtime_create(&config, &runtime));

    nethernet_runtime_config_init(&config);
    const nethernet_allocator incomplete = {.allocate = NULL, .release = NULL, .context = NULL};
    config.allocator = &incomplete;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_NULL(runtime);
}

static nethernet_runtime *create_runtime(const uint32_t worker_count)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    config.worker_count = worker_count;
    nethernet_runtime *runtime = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));

    return runtime;
}

static void ignore_addresses(void *context, const nethernet_status status, const nethernet_address *addresses,
                             const size_t count)
{
    (void)status;
    (void)addresses;
    (void)count;
    ++*(int *)context;
}

static void test_destroy_frees_lookups_still_queued(void)
{
    static const char *const hosts[] = {"127.0.0.1", "localhost"};

    for (uint32_t worker_count = 0; worker_count < 2; ++worker_count) {
        for (size_t index = 0; index < sizeof(hosts) / sizeof(hosts[0]); ++index) {
            nethernet_runtime *runtime = create_runtime(worker_count);
            int handled = 0;
            nethernet_name_lookup *lookup = NULL;
            TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                                  nethernet_name_lookup_start(nethernet_runtime_name_resolver(runtime),
                                                              nethernet_runtime_worker_at(runtime, 0), hosts[index],
                                                              80, ignore_addresses, &handled, &lookup));
            nethernet_runtime_destroy(runtime);
            TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
            TEST_ASSERT_EQUAL_INT(1, handled);
        }
    }
}

typedef struct relay_task {
    nethernet_worker_task task;
    nethernet_runtime *runtime;
    int *runs;
    int remaining;
} relay_task;

/* Frees its record after the last step; every step before goes through the other worker, if there is one. */
static void run_relay(nethernet_worker_task *task, nethernet_worker *worker)
{
    relay_task *relay = (relay_task *)task;
    nethernet_worker *next = nethernet_runtime_worker_at(relay->runtime, 1);
    TEST_ASSERT_TRUE(nethernet_worker_is_current(worker));
    ++*relay->runs;

    if (--relay->remaining == 0) {
        nethernet_release(nethernet_runtime_allocator(relay->runtime), relay, sizeof(*relay));

        return;
    }

    if (next == NULL || next == worker) {
        next = nethernet_runtime_worker_at(relay->runtime, 0);
    }

    nethernet_worker_post(next, &relay->task);
}

static void test_destroy_runs_tasks_posted_by_queued_tasks(void)
{
    static const uint32_t worker_counts[] = {0, 2};

    for (size_t index = 0; index < sizeof(worker_counts) / sizeof(worker_counts[0]); ++index) {
        nethernet_runtime *runtime = create_runtime(worker_counts[index]);
        relay_task *relay = nethernet_allocate_zeroed(nethernet_runtime_allocator(runtime), sizeof(*relay),
                                                      _Alignof(relay_task));
        TEST_ASSERT_NOT_NULL(relay);
        int runs = 0;
        *relay = (relay_task){.task.run = run_relay, .runtime = runtime, .runs = &runs, .remaining = 20};
        nethernet_worker_post(nethernet_runtime_worker_at(runtime, 0), &relay->task);
        nethernet_runtime_destroy(runtime);
        TEST_ASSERT_EQUAL_INT(20, runs);
        TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    }
}

static void test_destroy_ends_with_a_task_that_posts_itself(void)
{
    nethernet_runtime *runtime = create_runtime(0);
    int runs = 0;
    relay_task relay = {.task.run = run_relay, .runtime = runtime, .runs = &runs, .remaining = INT32_MAX};
    nethernet_worker_post(nethernet_runtime_worker_at(runtime, 0), &relay.task);
    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_GREATER_THAN_INT(0, runs);
}

typedef struct lookup_task {
    nethernet_worker_task task;
    nethernet_runtime *runtime;
    nethernet_status status;
    int handled;
} lookup_task;

static void run_lookup(nethernet_worker_task *task, nethernet_worker *worker)
{
    lookup_task *starter = (lookup_task *)task;
    nethernet_name_lookup *lookup = NULL;
    starter->status = nethernet_name_lookup_start(nethernet_runtime_name_resolver(starter->runtime), worker,
                                                  "localhost", 80, ignore_addresses, &starter->handled, &lookup);
}

static void test_queued_task_cannot_start_a_lookup_during_destroy(void)
{
    for (int started = 0; started < 2; ++started) {
        nethernet_runtime *runtime = create_runtime(0);

        if (started != 0) {
            TEST_ASSERT_NOT_NULL(nethernet_runtime_name_resolver(runtime));
        }

        lookup_task starter = {.task.run = run_lookup, .runtime = runtime, .status = NETHERNET_STATUS_OK};
        nethernet_worker_post(nethernet_runtime_worker_at(runtime, 0), &starter.task);
        nethernet_runtime_destroy(runtime);
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, starter.status);
        TEST_ASSERT_EQUAL_INT(0, starter.handled);
        TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_config_defaults);
    RUN_TEST(test_caller_driven_runtime);
    RUN_TEST(test_threaded_runtime);
    RUN_TEST(test_memory_budget_is_enforced);
    RUN_TEST(test_provider_failure_at_every_step_is_clean);
    RUN_TEST(test_the_runtime_writes_to_the_logger_of_the_application);
    RUN_TEST(test_a_logger_without_room_for_the_categories_is_refused);
    RUN_TEST(test_rejects_invalid_configuration);
    RUN_TEST(test_destroy_frees_lookups_still_queued);
    RUN_TEST(test_destroy_runs_tasks_posted_by_queued_tasks);
    RUN_TEST(test_destroy_ends_with_a_task_that_posts_itself);
    RUN_TEST(test_queued_task_cannot_start_a_lookup_during_destroy);

    return UNITY_END();
}
