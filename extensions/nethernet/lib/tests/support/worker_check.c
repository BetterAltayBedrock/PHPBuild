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
 * @file worker_check.c
 * @brief Failure counter of the checks made on worker threads.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "worker_check.h"

#include <stdio.h>

#include "core/concurrency/atomic.h"

static nethernet_atomic_u32 worker_check_failed;

void test_worker_check_reset(void)
{
    nethernet_atomic_u32_store(&worker_check_failed, 0);
}

void test_worker_check(const bool held, const char *expression, const char *file, const int line)
{
    if (held) {
        return;
    }

    (void)nethernet_atomic_u32_fetch_add(&worker_check_failed, 1);
    (void)fprintf(stderr, "%s:%d: check on a worker failed: %s\n", file, line, expression);
}

uint32_t test_worker_check_failures(void)
{
    return nethernet_atomic_u32_load(&worker_check_failed);
}
