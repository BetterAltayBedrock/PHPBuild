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
 * @file secure_zero.c
 * @brief Erasure of secrets that the compiler cannot remove as a dead store.
 */

#include "security/crypto/secure_zero.h"

#include <mbedtls/platform_util.h>

void nethernet_secure_zero(void *data, const size_t size)
{
    if (data != NULL && size > 0) {
        mbedtls_platform_zeroize(data, size);
    }
}
