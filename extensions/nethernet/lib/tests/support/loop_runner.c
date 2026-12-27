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
 * @file loop_runner.c
 * @brief Test helper that runs an event loop until a condition holds or a time limit passes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "loop_runner.h"

#include "core/timing/monotonic_clock/monotonic_clock.h"

bool loop_runner_run_until(nethernet_event_loop *loop, const loop_runner_condition condition, void *context,
                           const uint32_t limit_ms)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + limit_ms;

    while (!condition(context)) {
        const uint64_t now = nethernet_monotonic_clock_now_ms();

        if (now >= deadline) {
            return false;
        }

        const uint64_t remaining = deadline - now;

        if (nethernet_event_loop_wait(loop, remaining > 50 ? 50u : (uint32_t)remaining) != NETHERNET_STATUS_OK) {
            return false;
        }
    }

    return true;
}

bool loop_runner_flag_is_set(void *flag)
{
    return *(volatile bool *)flag;
}
