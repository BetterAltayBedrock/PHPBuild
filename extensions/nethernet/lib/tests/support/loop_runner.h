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
 * @file loop_runner.h
 * @brief Test helper that runs an event loop until a condition holds or a time limit passes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
