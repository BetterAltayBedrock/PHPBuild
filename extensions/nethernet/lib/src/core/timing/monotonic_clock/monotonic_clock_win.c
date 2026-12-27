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
 * @file monotonic_clock_win.c
 * @brief Windows variant of the monotonic clock.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
