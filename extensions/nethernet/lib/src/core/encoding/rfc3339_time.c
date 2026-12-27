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
 * @file rfc3339_time.c
 * @brief Reading of RFC 3339 timestamps such as "2026-12-04T18:41:07.1234567Z".
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/rfc3339_time.h"

#include "core/encoding/civil_time.h"

static bool rfc3339_digits(const char *text, const size_t size, const size_t offset, const size_t count, int *out)
{
    int value = 0;

    if (offset + count > size) {
        return false;
    }

    for (size_t index = 0; index < count; ++index) {
        const char character = text[offset + index];

        if (character < '0' || character > '9') {
            return false;
        }

        value = (value * 10) + (character - '0');
    }

    *out = value;

    return true;
}

bool nethernet_rfc3339_time_parse(const char *text, const size_t size, int64_t *out_seconds)
{
    nethernet_civil_time time = {0};
    int64_t seconds = 0;

    if (!rfc3339_digits(text, size, 0, 4, &time.year) || size < 20 || text[4] != '-' ||
        !rfc3339_digits(text, size, 5, 2, &time.month) || text[7] != '-' ||
        !rfc3339_digits(text, size, 8, 2, &time.day) || (text[10] != 'T' && text[10] != 't' && text[10] != ' ') ||
        !rfc3339_digits(text, size, 11, 2, &time.hour) || text[13] != ':' ||
        !rfc3339_digits(text, size, 14, 2, &time.minute) || text[16] != ':' ||
        !rfc3339_digits(text, size, 17, 2, &time.second) || !nethernet_civil_time_seconds(&time, &seconds)) {
        return false;
    }

    size_t offset = 19;

    if (offset < size && text[offset] == '.') {
        ++offset;

        while (offset < size && text[offset] >= '0' && text[offset] <= '9') {
            ++offset;
        }
    }

    int64_t zone;

    if (offset + 1 == size && (text[offset] == 'Z' || text[offset] == 'z')) {
        zone = 0;
    } else if (offset + 6 == size && (text[offset] == '+' || text[offset] == '-') && text[offset + 3] == ':') {
        int zone_hour = 0;
        int zone_minute = 0;

        if (!rfc3339_digits(text, size, offset + 1, 2, &zone_hour) ||
            !rfc3339_digits(text, size, offset + 4, 2, &zone_minute) || zone_hour > 23 || zone_minute > 59) {
            return false;
        }

        zone = (int64_t)((zone_hour * 3600) + (zone_minute * 60)) * (text[offset] == '+' ? 1 : -1);
    } else {
        return false;
    }

    *out_seconds = seconds - zone;

    return true;
}
