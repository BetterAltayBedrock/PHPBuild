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
 * @file constant_time.c
 * @brief Comparisons whose duration does not depend on the compared bytes.
 */

#include "security/crypto/constant_time.h"

#include <stdint.h>

bool nethernet_constant_time_equal(const void *left, const void *right, const size_t size)
{
    const volatile uint8_t *left_bytes = left;
    const volatile uint8_t *right_bytes = right;
    uint8_t difference = 0;

    for (size_t index = 0; index < size; index++) {
        difference = (uint8_t)((unsigned)difference | ((unsigned)left_bytes[index] ^ (unsigned)right_bytes[index]));
    }

    return difference == 0;
}
