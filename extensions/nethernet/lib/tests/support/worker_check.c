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
 * @file worker_check.c
 * @brief Failure counter of the checks made on worker threads.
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
