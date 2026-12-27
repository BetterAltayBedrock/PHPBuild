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
 * @file crypto_library.h
 * @brief Process-wide start-up of the PSA crypto library shared by every runtime and worker.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_H
#define NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_H

#include "nethernet/status.h"

/**
 * @brief Initializes the crypto library on first use; later calls only confirm it is ready.
 *
 * The library stays initialized for the rest of the process, because other runtimes may share it.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 * @note Thread-safe.
 */
nethernet_status nethernet_crypto_library_acquire(void);

#endif /* NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_H */
