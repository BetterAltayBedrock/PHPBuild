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
 * @file tf_psa_crypto_user_config.h
 * @brief TF-PSA-Crypto settings applied on top of its default configuration for libnethernet.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_TF_PSA_CRYPTO_USER_CONFIG_H
#define NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_TF_PSA_CRYPTO_USER_CONFIG_H

/*
 * PSA crypto is shared by every worker thread, so its internal state needs locking. Linux uses the
 * pthread layer; Windows provides SRW locks and condition variables through threading_alt.h.
 */
#define MBEDTLS_THREADING_C

#ifdef _WIN32
#  define MBEDTLS_THREADING_ALT
#else
#  define MBEDTLS_THREADING_PTHREAD
#endif

#endif /* NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_TF_PSA_CRYPTO_USER_CONFIG_H */
