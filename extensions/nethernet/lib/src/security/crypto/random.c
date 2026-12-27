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
 * @file random.c
 * @brief Cryptographically secure random bytes.
 */

#include "security/crypto/random.h"

#include <string.h>

#include <psa/crypto.h>

nethernet_status nethernet_random_fill(void *buffer, const size_t size)
{
    if (size == 0) {
        return NETHERNET_STATUS_OK;
    }

    return psa_generate_random(buffer, size) == PSA_SUCCESS ? NETHERNET_STATUS_OK : NETHERNET_STATUS_CRYPTO_FAILURE;
}

nethernet_status nethernet_random_u64(uint64_t *out_value)
{
    uint8_t bytes[sizeof(uint64_t)];
    const nethernet_status status = nethernet_random_fill(bytes, sizeof(bytes));

    if (status == NETHERNET_STATUS_OK) {
        memcpy(out_value, bytes, sizeof(bytes));
    }

    return status;
}
