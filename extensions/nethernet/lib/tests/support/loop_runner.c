/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file loop_runner.c
 * @brief Test helper that runs an event loop until a condition holds or a time limit passes.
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
