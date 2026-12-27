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
 * @file constant_time.h
 * @brief Comparisons whose duration does not depend on the compared bytes.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_CONSTANT_TIME_H
#define NETHERNET_SECURITY_CRYPTO_CONSTANT_TIME_H

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Compares two byte ranges of equal length without early exit.
 *
 * @param left  First range.
 * @param right Second range.
 * @param size  Number of bytes compared.
 * @return True when the ranges are equal.
 */
bool nethernet_constant_time_equal(const void *left, const void *right, size_t size);

#endif /* NETHERNET_SECURITY_CRYPTO_CONSTANT_TIME_H */
