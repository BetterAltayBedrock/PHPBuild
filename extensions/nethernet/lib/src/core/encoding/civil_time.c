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
 * @file civil_time.c
 * @brief Calendar conversion with the days-from-civil algorithm.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/civil_time.h"

/* Days from 1970-01-01 to a civil date. */
static int64_t civil_days(const int year, const int month, const int day)
{
    const int64_t shifted = month <= 2 ? year - 1 : year;
    const int64_t era = shifted / 400;
    const int64_t year_of_era = shifted - (era * 400);
    const int64_t day_of_year = (((153 * (month + (month > 2 ? -3 : 9))) + 2) / 5) + day - 1;
    const int64_t day_of_era = (year_of_era * 365) + (year_of_era / 4) - (year_of_era / 100) + day_of_year;

    return (era * 146097) + day_of_era - 719468;
}

static int civil_month_length(const int year, const int month)
{
    static const int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;

    return month == 2 && leap ? 29 : lengths[month - 1];
}

bool nethernet_civil_time_seconds(const nethernet_civil_time *time, int64_t *out_seconds)
{
    if (time->year < 1970 || time->year > 9999 || time->month < 1 || time->month > 12 || time->day < 1 ||
        time->day > civil_month_length(time->year, time->month) || time->hour < 0 || time->hour > 23 ||
        time->minute < 0 || time->minute > 59 || time->second < 0 || time->second > 60) {
        return false;
    }

    *out_seconds = (civil_days(time->year, time->month, time->day) * 86400) + ((int64_t)time->hour * 3600) +
                   ((int64_t)time->minute * 60) + time->second;

    return true;
}
