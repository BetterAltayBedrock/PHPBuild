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
 * @file civil_time.h
 * @brief Conversion of a calendar date and time of day in UTC to Unix seconds.
 */

#ifndef NETHERNET_CORE_ENCODING_CIVIL_TIME_H
#define NETHERNET_CORE_ENCODING_CIVIL_TIME_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Date in the proleptic Gregorian calendar and time of day in UTC. */
typedef struct nethernet_civil_time {
    int year;   /**< Year, 1970 to 9999. */
    int month;  /**< Month, 1 to 12. */
    int day;    /**< Day of the month, from 1. */
    int hour;   /**< Hour, 0 to 23. */
    int minute; /**< Minute, 0 to 59. */
    int second; /**< Second, 0 to 60; a leap second counts as the next second. */
} nethernet_civil_time;

/**
 * @brief Converts a date and time to Unix seconds.
 *
 * @param time        Date and time.
 * @param out_seconds Receives the Unix time.
 * @return True when every field is within its range and the day exists in the month.
 */
bool nethernet_civil_time_seconds(const nethernet_civil_time *time, int64_t *out_seconds);

#endif /* NETHERNET_CORE_ENCODING_CIVIL_TIME_H */
