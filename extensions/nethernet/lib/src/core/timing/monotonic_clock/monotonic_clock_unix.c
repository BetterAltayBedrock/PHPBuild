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
 * @file monotonic_clock_unix.c
 * @brief POSIX variant of the monotonic clock.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
