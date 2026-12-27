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
 * @file crypto_library.c
 * @brief Process-wide start-up of the PSA crypto library.
 */

#include "security/crypto/crypto_library/crypto_library.h"

#include <psa/crypto.h>

#include "security/crypto/crypto_library/crypto_library_os.h"

nethernet_status nethernet_crypto_library_acquire(void)
{
    const nethernet_status status = nethernet_crypto_library_os_prepare_threading();

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    /* psa_crypto_init() is idempotent and serialized internally once threading is installed. */

    return psa_crypto_init() == PSA_SUCCESS ? NETHERNET_STATUS_OK : NETHERNET_STATUS_CRYPTO_FAILURE;
}
