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
 * @file rfc3339_time.h
 * @brief Reading of RFC 3339 timestamps such as "2026-12-04T18:41:07.1234567Z".
 */

#ifndef NETHERNET_CORE_ENCODING_RFC3339_TIME_H
#define NETHERNET_CORE_ENCODING_RFC3339_TIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Converts a timestamp to Unix seconds; fractions are dropped and offsets applied.
 *
 * @param text        Timestamp; not necessarily terminated.
 * @param size        Text size.
 * @param out_seconds Receives the Unix time.
 * @return True for a valid timestamp between the years 1970 and 9999.
 */
bool nethernet_rfc3339_time_parse(const char *text, size_t size, int64_t *out_seconds);

#endif /* NETHERNET_CORE_ENCODING_RFC3339_TIME_H */
