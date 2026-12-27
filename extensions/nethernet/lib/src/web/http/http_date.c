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
 * @file http_date.c
 * @brief HTTP date parser over a cursor that consumes fixed-width fields.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_date.h"

#include "core/encoding/civil_time.h"

#define HTTP_DATE_ZONE           "gmt"
#define HTTP_DATE_SHORT_DAY_NAME 3u

/* Remaining text of a date. */
typedef struct http_date_cursor {
    const char *text; /* Next character. */
    size_t size;      /* Characters left. */
} http_date_cursor;

static char date_lower(const char character)
{
    return character >= 'A' && character <= 'Z' ? (char)(character - 'A' + 'a') : character;
}

static bool date_skip(http_date_cursor *cursor, const char character)
{
    if (cursor->size == 0 || cursor->text[0] != character) {
        return false;
    }

    cursor->text++;
    cursor->size--;

    return true;
}

/* Reads exactly @p count digits. */
static bool date_digits(http_date_cursor *cursor, const size_t count, int *out)
{
    int value = 0;

    if (cursor->size < count) {
        return false;
    }

    for (size_t index = 0; index < count; ++index) {
        const char character = cursor->text[index];

        if (character < '0' || character > '9') {
            return false;
        }

        value = (value * 10) + (character - '0');
    }

    cursor->text += count;
    cursor->size -= count;
    *out = value;

    return true;
}

/* Consumes @p word, given in lower case, ignoring the case of the text. */
static bool date_word(http_date_cursor *cursor, const char *word, const size_t size)
{
    if (cursor->size < size) {
        return false;
    }

    for (size_t index = 0; index < size; ++index) {
        if (date_lower(cursor->text[index]) != word[index]) {
            return false;
        }
    }

    cursor->text += size;
    cursor->size -= size;

    return true;
}

static bool date_month(http_date_cursor *cursor, int *out)
{
    static const char names[12][4] = {
        "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec",
    };

    for (int month = 0; month < 12; ++month) {
        if (date_word(cursor, names[month], 3)) {
            *out = month + 1;

            return true;
        }
    }

    return false;
}

static bool date_clock(http_date_cursor *cursor, nethernet_civil_time *time)
{
    return date_digits(cursor, 2, &time->hour) && date_skip(cursor, ':') && date_digits(cursor, 2, &time->minute) &&
           date_skip(cursor, ':') && date_digits(cursor, 2, &time->second);
}

static bool date_zone(http_date_cursor *cursor)
{
    return date_skip(cursor, ' ') && date_word(cursor, HTTP_DATE_ZONE, sizeof(HTTP_DATE_ZONE) - 1);
}

/* "06 Nov 1994 08:49:37 GMT" after the day name and its comma. */
static bool date_fixed(http_date_cursor *cursor, nethernet_civil_time *time)
{
    return date_digits(cursor, 2, &time->day) && date_skip(cursor, ' ') && date_month(cursor, &time->month) &&
           date_skip(cursor, ' ') && date_digits(cursor, 4, &time->year) && date_skip(cursor, ' ') &&
           date_clock(cursor, time) && date_zone(cursor);
}

/* "06-Nov-94 08:49:37 GMT" after the day name and its comma. */
static bool date_rfc850(http_date_cursor *cursor, nethernet_civil_time *time)
{
    int year = 0;

    if (!date_digits(cursor, 2, &time->day) || !date_skip(cursor, '-') || !date_month(cursor, &time->month) ||
        !date_skip(cursor, '-') || !date_digits(cursor, 2, &year) || !date_skip(cursor, ' ') ||
        !date_clock(cursor, time) || !date_zone(cursor)) {
        return false;
    }

    time->year = year < 70 ? 2000 + year : 1900 + year;

    return true;
}

/* "Nov  6 08:49:37 1994" after the day name; the day is padded with a space. */
static bool date_asctime(http_date_cursor *cursor, nethernet_civil_time *time)
{
    if (!date_month(cursor, &time->month) || !date_skip(cursor, ' ')) {
        return false;
    }

    const size_t day_digits = date_skip(cursor, ' ') ? 1 : 2;
    const bool day = date_digits(cursor, day_digits, &time->day);

    return day && date_skip(cursor, ' ') && date_clock(cursor, time) && date_skip(cursor, ' ') &&
           date_digits(cursor, 4, &time->year);
}

bool nethernet_http_date_parse(const nethernet_text_view text, int64_t *out_seconds)
{
    http_date_cursor cursor = {.text = text.data, .size = text.size};
    nethernet_civil_time time = {0};
    int64_t seconds = 0;
    size_t name = 0;

    while (name < cursor.size && date_lower(cursor.text[name]) >= 'a' && date_lower(cursor.text[name]) <= 'z') {
        ++name;
    }

    if (text.data == NULL || name < HTTP_DATE_SHORT_DAY_NAME || name == cursor.size) {
        return false;
    }

    cursor.text += name;
    cursor.size -= name;
    const bool short_name = name == HTTP_DATE_SHORT_DAY_NAME;
    bool parsed = false;

    if (!date_skip(&cursor, ',')) {
        parsed = short_name && date_skip(&cursor, ' ') && date_asctime(&cursor, &time);
    } else if (date_skip(&cursor, ' ')) {
        if (short_name) {
            parsed = date_fixed(&cursor, &time);
        } else {
            parsed = date_rfc850(&cursor, &time);
        }
    }

    if (!parsed || cursor.size != 0 || !nethernet_civil_time_seconds(&time, &seconds)) {
        return false;
    }

    *out_seconds = seconds;

    return true;
}
