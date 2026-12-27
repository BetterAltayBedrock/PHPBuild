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
 * @file test_monotonic_clock.c
 * @brief Tests for the monotonic clock.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/concurrency/thread/thread.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/monotonic_clock/monotonic_clock_os.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_never_goes_backwards(void)
{
    uint64_t previous = nethernet_monotonic_clock_os_now_ns();

    for (int index = 0; index < 100000; index++) {
        const uint64_t current = nethernet_monotonic_clock_os_now_ns();
        TEST_ASSERT_GREATER_OR_EQUAL_UINT64(previous, current);
        previous = current;
    }
}

static void test_time_passes_in_milliseconds(void)
{
    const uint64_t start_ms = nethernet_monotonic_clock_now_ms();
    nethernet_thread_sleep_ms(50);

    const uint64_t elapsed_ms = nethernet_monotonic_clock_now_ms() - start_ms;
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(40, elapsed_ms);
    TEST_ASSERT_LESS_THAN_UINT64(2000, elapsed_ms);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_never_goes_backwards);
    RUN_TEST(test_time_passes_in_milliseconds);

    return UNITY_END();
}
