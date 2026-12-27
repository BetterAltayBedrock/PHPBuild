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
 * @file secure_zero.h
 * @brief Erasure of secrets that the compiler cannot remove as a dead store.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_SECURE_ZERO_H
#define NETHERNET_SECURITY_CRYPTO_SECURE_ZERO_H

#include <stddef.h>

/**
 * @brief Overwrites a byte range with zeros.
 *
 * @param data Bytes; may be null when @p size is zero.
 * @param size Number of bytes.
 */
void nethernet_secure_zero(void *data, size_t size);

#endif /* NETHERNET_SECURITY_CRYPTO_SECURE_ZERO_H */
