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
 * @file monotonic_clock_unix.c
 * @brief POSIX variant of the monotonic clock.
 */

#define _GNU_SOURCE

#include <time.h>

#include "core/timing/monotonic_clock/monotonic_clock_os.h"

uint64_t nethernet_monotonic_clock_os_now_ns(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    return ((uint64_t)now.tv_sec * 1000000000u) + (uint64_t)now.tv_nsec;
}
