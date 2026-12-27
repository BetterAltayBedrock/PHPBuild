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
 * @file decimal_text.h
 * @brief Unsigned decimal numbers in text form.
 */

#ifndef NETHERNET_CORE_ENCODING_DECIMAL_TEXT_H
#define NETHERNET_CORE_ENCODING_DECIMAL_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Parses a run of ASCII digits.
 *
 * @param text      Digits; no sign, spaces or prefix. Need not be null-terminated.
 * @param size      Number of characters in @p text; zero is rejected.
 * @param limit     Largest accepted value.
 * @param out_value Receives the value on success; unchanged on failure.
 * @return True when @p text holds only digits and its value does not exceed @p limit.
 */
bool nethernet_decimal_parse_u64(const char *text, size_t size, uint64_t limit, uint64_t *out_value);

/**
 * @brief Writes the digits of a value without a terminator.
 *
 * @param value    Value to write.
 * @param buffer   Destination.
 * @param capacity Size of @p buffer.
 * @return Number of digits written, or zero when they do not fit; the buffer is then untouched.
 */
size_t nethernet_decimal_format_u64(uint64_t value, char *buffer, size_t capacity);

#endif /* NETHERNET_CORE_ENCODING_DECIMAL_TEXT_H */
