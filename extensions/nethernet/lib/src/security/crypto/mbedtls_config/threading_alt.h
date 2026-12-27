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
 * @file threading_alt.h
 * @brief Windows threading primitives handed to TF-PSA-Crypto when MBEDTLS_THREADING_ALT is set.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_THREADING_ALT_H
#define NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_THREADING_ALT_H

/* winsock2.h first: Mbed TLS includes it later and it must precede windows.h. */
#include <winsock2.h>
#include <windows.h>

/** @brief Mutex type used by TF-PSA-Crypto on Windows. */
typedef SRWLOCK mbedtls_platform_mutex_t;

/** @brief Condition variable type used by TF-PSA-Crypto on Windows. */
typedef CONDITION_VARIABLE mbedtls_platform_condition_variable_t;

#endif /* NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_THREADING_ALT_H */
