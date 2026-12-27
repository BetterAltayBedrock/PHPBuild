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
 * @file crypto_library_os.h
 * @brief Function each platform variant of the crypto library start-up provides.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_OS_H
#define NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_OS_H

#include "nethernet/status.h"

/**
 * @brief Installs the threading primitives the crypto library needs, exactly once per process.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 * @note Thread-safe.
 */
nethernet_status nethernet_crypto_library_os_prepare_threading(void);

#endif /* NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_OS_H */
