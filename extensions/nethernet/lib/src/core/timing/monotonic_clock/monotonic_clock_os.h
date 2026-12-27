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
 * @file monotonic_clock_os.h
 * @brief Function each platform variant of the monotonic clock provides.
 */

#ifndef NETHERNET_CORE_TIMING_MONOTONIC_CLOCK_MONOTONIC_CLOCK_OS_H
#define NETHERNET_CORE_TIMING_MONOTONIC_CLOCK_MONOTONIC_CLOCK_OS_H

#include <stdint.h>

/** @brief Returns the platform monotonic time in nanoseconds. */
uint64_t nethernet_monotonic_clock_os_now_ns(void);

#endif /* NETHERNET_CORE_TIMING_MONOTONIC_CLOCK_MONOTONIC_CLOCK_OS_H */
