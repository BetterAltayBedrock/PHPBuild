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
 * @file worker_check.h
 * @brief Checks for callbacks that run on worker threads, where a Unity assertion must not be used: a failed assertion
 * unwinds with longjmp into the frame of the test thread, from the wrong thread.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TESTS_WORKER_CHECK_H
#define NETHERNET_TESTS_WORKER_CHECK_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Forgets the failures recorded so far; call it from setUp(). */
void test_worker_check_reset(void);

/**
 * @brief Records a failed check and prints where it is. Any thread.
 *
 * @param held       Outcome of the check.
 * @param expression Text of the check.
 * @param file       Source file.
 * @param line       Source line.
 */
void test_worker_check(bool held, const char *expression, const char *file, int line);

/** @brief Returns the number of failed checks since the last reset; assert on it from the test thread. */
uint32_t test_worker_check_failures(void);

/** @brief Checks a condition inside a callback that may run on a worker thread. */
#define TEST_WORKER_CHECK(condition) test_worker_check((condition), #condition, __FILE__, __LINE__)

#endif /* NETHERNET_TESTS_WORKER_CHECK_H */
