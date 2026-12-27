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
 * @file decimal_text.c
 * @brief Unsigned decimal numbers in text form.
 */

#include "core/encoding/decimal_text.h"

bool nethernet_decimal_parse_u64(const char *text, const size_t size, const uint64_t limit, uint64_t *out_value)
{
    if (text == NULL || size == 0) {
        return false;
    }

    uint64_t value = 0;

    for (size_t index = 0; index < size; index++) {
        const char digit = text[index];

        if (digit < '0' || digit > '9') {
            return false;
        }

        const uint64_t digit_value = (uint64_t)(digit - '0');

        if (digit_value > limit || value > (limit - digit_value) / 10) {
            return false;
        }

        value = (value * 10) + digit_value;
    }

    *out_value = value;

    return true;
}

size_t nethernet_decimal_format_u64(uint64_t value, char *buffer, const size_t capacity)
{
    char digits[20];
    size_t count = 0;

    do {
        digits[count] = (char)('0' + (value % 10));
        count++;
        value /= 10;
    } while (value != 0);

    if (buffer == NULL || count > capacity) {
        return 0;
    }

    for (size_t index = 0; index < count; index++) {
        buffer[index] = digits[count - 1 - index];
    }

    return count;
}
