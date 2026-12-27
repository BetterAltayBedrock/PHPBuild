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
 * @file loop_runner.h
 * @brief Test helper that runs an event loop until a condition holds or a time limit passes.
 */

#ifndef NETHERNET_TESTS_LOOP_RUNNER_H
#define NETHERNET_TESTS_LOOP_RUNNER_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/net/event_loop/event_loop.h"

/** @brief Condition checked between loop iterations. */
typedef bool (*loop_runner_condition)(void *context);

/**
 * @brief Waits on @p loop until @p condition returns true.
 *
 * @param loop       Loop to run.
 * @param condition  Condition to check.
 * @param context    Argument of @p condition.
 * @param limit_ms   Longest total run time.
 * @return True when the condition was met within the limit.
 */
bool loop_runner_run_until(nethernet_event_loop *loop, loop_runner_condition condition, void *context,
                           uint32_t limit_ms);

/** @brief Condition that is true once the pointed-to flag is set. */
bool loop_runner_flag_is_set(void *flag);

#endif /* NETHERNET_TESTS_LOOP_RUNNER_H */
