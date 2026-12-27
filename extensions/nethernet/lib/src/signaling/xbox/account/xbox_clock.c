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
 * @file xbox_clock.c
 * @brief Clock correction from the Date header of the services.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/account/xbox_clock.h"

#include <time.h>

#include "web/http/http_date.h"

#define XBOX_CLOCK_HEADER_DATE    "Date"
#define XBOX_CLOCK_NANOSECONDS    1000000000LL
#define XBOX_CLOCK_LONGEST_SKEW_S (100LL * 366 * 86400)

bool nethernet_xbox_clock_observe(nethernet_xbox_clock *clock, const nethernet_http_message *response,
                                  const int64_t system_s)
{
    int64_t service_s = 0;

    if (!nethernet_http_date_parse(nethernet_http_message_header(response, XBOX_CLOCK_HEADER_DATE), &service_s)) {
        return false;
    }

    int64_t skew = service_s - system_s;

    if (skew > XBOX_CLOCK_LONGEST_SKEW_S || skew < -XBOX_CLOCK_LONGEST_SKEW_S) {
        return false;
    }

    if (skew >= -NETHERNET_XBOX_CLOCK_TOLERANCE_S && skew <= NETHERNET_XBOX_CLOCK_TOLERANCE_S) {
        skew = 0;
    }

    const int64_t change = skew - nethernet_xbox_clock_skew_s(clock);
    nethernet_atomic_u64_store(&clock->skew_s, (uint64_t)skew);

    return change > NETHERNET_XBOX_CLOCK_TOLERANCE_S || change < -NETHERNET_XBOX_CLOCK_TOLERANCE_S;
}

int64_t nethernet_xbox_clock_skew_s(const nethernet_xbox_clock *clock)
{
    return (int64_t)nethernet_atomic_u64_load(&clock->skew_s);
}

int64_t nethernet_xbox_clock_system_s(void)
{
    return time(NULL);
}

int64_t nethernet_xbox_clock_now_s(const nethernet_xbox_clock *clock)
{
    return nethernet_xbox_clock_system_s() + nethernet_xbox_clock_skew_s(clock);
}

int64_t nethernet_xbox_clock_now_ns(const nethernet_xbox_clock *clock)
{
    struct timespec now;
    const int64_t skew_ns = nethernet_xbox_clock_skew_s(clock) * XBOX_CLOCK_NANOSECONDS;

    if (timespec_get(&now, TIME_UTC) != TIME_UTC) {
        return (nethernet_xbox_clock_system_s() * XBOX_CLOCK_NANOSECONDS) + skew_ns;
    }

    return (now.tv_sec * XBOX_CLOCK_NANOSECONDS) + now.tv_nsec + skew_ns;
}
