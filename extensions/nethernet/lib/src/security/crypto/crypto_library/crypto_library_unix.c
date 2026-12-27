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
 * @file crypto_library_unix.c
 * @brief Linux variant of the crypto library start-up; the pthread layer needs no registration.
 */

#include "security/crypto/crypto_library/crypto_library_os.h"

nethernet_status nethernet_crypto_library_os_prepare_threading(void)
{
    return NETHERNET_STATUS_OK;
}
