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
 * @file monotonic_clock.c
 * @brief Monotonic clock: unit conversions over the platform time source.
 */

#include "core/timing/monotonic_clock/monotonic_clock.h"

#include "core/timing/monotonic_clock/monotonic_clock_os.h"

uint64_t nethernet_monotonic_clock_now_ms(void)
{
    return nethernet_monotonic_clock_os_now_ns() / 1000000u;
}
