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
 * @file monotonic_clock_win.c
 * @brief Windows variant of the monotonic clock.
 */

#include <windows.h>

#include "core/timing/monotonic_clock/monotonic_clock_os.h"

uint64_t nethernet_monotonic_clock_os_now_ns(void)
{
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;
    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);

    /* Split the conversion so the multiplication cannot overflow for large counter values. */
    const uint64_t ticks = (uint64_t)counter.QuadPart;
    const uint64_t per_second = (uint64_t)frequency.QuadPart;

    return ((ticks / per_second) * 1000000000u) + ((ticks % per_second) * 1000000000u / per_second);
}
