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
 * @file monotonic_clock.h
 * @brief Monotonic clock for timeouts and timers; unaffected by changes of the wall clock.
 */

#ifndef NETHERNET_CORE_TIMING_MONOTONIC_CLOCK_MONOTONIC_CLOCK_H
#define NETHERNET_CORE_TIMING_MONOTONIC_CLOCK_MONOTONIC_CLOCK_H

#include <stdint.h>

/**
 * @brief Returns the monotonic time in milliseconds from an unspecified origin.
 *
 * @note Thread-safe.
 */
uint64_t nethernet_monotonic_clock_now_ms(void);

#endif /* NETHERNET_CORE_TIMING_MONOTONIC_CLOCK_MONOTONIC_CLOCK_H */
