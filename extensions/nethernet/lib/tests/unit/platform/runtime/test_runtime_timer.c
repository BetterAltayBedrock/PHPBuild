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
 * @file test_runtime_timer.c
 * @brief Tests of the timers of a caller-driven runtime.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>

#include "nethernet/runtime.h"
#include "nethernet/timer.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_runtime *runtime;

typedef struct timer_probe {
    uint32_t fired;                 /**< Calls of the function. */
    uint64_t fired_at;              /**< Time of the last call. */
    uint32_t restarts;              /**< Times the function starts the timer again. */
    bool destroy;                   /**< The function destroys the timer. */
    nethernet_runtime_timer *timer; /**< Timer of the probe. */
} timer_probe;

static void probe_fired(nethernet_runtime_timer *timer, void *user)
{
    timer_probe *const probe = user;

    probe->fired++;
    probe->fired_at = nethernet_runtime_now_ms(runtime);

    if (probe->destroy) {
        nethernet_runtime_timer_destroy(timer);
        probe->timer = NULL;

        return;
    }

    if (probe->restarts > 0) {
        probe->restarts--;
        nethernet_runtime_timer_start(timer, 1);
    }
}

void setUp(void)
{
    nethernet_runtime_config config;

    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
}

void tearDown(void)
{
    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void poll_until(const timer_probe *probe, const uint32_t calls)
{
    const uint64_t deadline = nethernet_runtime_now_ms(runtime) + 2000U;

    while (probe->fired < calls && nethernet_runtime_now_ms(runtime) < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 50));
    }
}

static void test_timer_fires_once_after_its_delay(void)
{
    timer_probe probe = {0};
    const uint64_t started = nethernet_runtime_now_ms(runtime);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_runtime_timer_create(runtime, probe_fired, &probe, &probe.timer));
    TEST_ASSERT_FALSE(nethernet_runtime_timer_active(probe.timer));
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, nethernet_runtime_timer_deadline(probe.timer));
    nethernet_runtime_timer_start(probe.timer, 20);
    TEST_ASSERT_TRUE(nethernet_runtime_timer_active(probe.timer));
    poll_until(&probe, 1);
    TEST_ASSERT_EQUAL_UINT32(1, probe.fired);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(started + 20U, probe.fired_at);
    TEST_ASSERT_FALSE(nethernet_runtime_timer_active(probe.timer));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 30));
    TEST_ASSERT_EQUAL_UINT32(1, probe.fired);
    nethernet_runtime_timer_destroy(probe.timer);
}

static void test_timer_can_restart_and_stop(void)
{
    timer_probe probe = {.restarts = 3};

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_runtime_timer_create(runtime, probe_fired, &probe, &probe.timer));
    nethernet_runtime_timer_start_at(probe.timer, nethernet_runtime_now_ms(runtime));
    poll_until(&probe, 4);
    TEST_ASSERT_EQUAL_UINT32(4, probe.fired);

    nethernet_runtime_timer_start(probe.timer, 10);
    nethernet_runtime_timer_stop(probe.timer);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 30));
    TEST_ASSERT_EQUAL_UINT32(4, probe.fired);
    nethernet_runtime_timer_destroy(probe.timer);
}

static void test_timer_can_destroy_itself(void)
{
    timer_probe probe = {.destroy = true};

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_runtime_timer_create(runtime, probe_fired, &probe, &probe.timer));
    nethernet_runtime_timer_start(probe.timer, 0);
    poll_until(&probe, 1);
    TEST_ASSERT_NULL(probe.timer);
}

static void test_wake_ends_a_poll(void)
{
    const uint64_t started = nethernet_runtime_now_ms(runtime);

    nethernet_runtime_wake(runtime);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 2000));
    TEST_ASSERT_LESS_THAN_UINT64(started + 1000U, nethernet_runtime_now_ms(runtime));
}

static void test_runtime_with_workers_has_no_timers(void)
{
    nethernet_runtime_config config;
    nethernet_runtime *threaded = NULL;
    nethernet_runtime_timer *timer = NULL;
    timer_probe probe = {0};

    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    config.worker_count = 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &threaded));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE,
                          nethernet_runtime_timer_create(threaded, probe_fired, &probe, &timer));
    TEST_ASSERT_NULL(timer);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_runtime_timer_create(runtime, NULL, &probe, &timer));
    nethernet_runtime_wake(threaded);
    nethernet_runtime_destroy(threaded);
    nethernet_runtime_timer_start(NULL, 1);
    nethernet_runtime_timer_stop(NULL);
    nethernet_runtime_timer_destroy(NULL);
    TEST_ASSERT_FALSE(nethernet_runtime_timer_active(NULL));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_timer_fires_once_after_its_delay);
    RUN_TEST(test_timer_can_restart_and_stop);
    RUN_TEST(test_timer_can_destroy_itself);
    RUN_TEST(test_wake_ends_a_poll);
    RUN_TEST(test_runtime_with_workers_has_no_timers);

    return UNITY_END();
}
