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
 * @file hmac_key.h
 * @brief HMAC-SHA1 key held by the crypto library, as used by STUN message integrity.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_HMAC_KEY_H
#define NETHERNET_SECURITY_CRYPTO_HMAC_KEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <psa/crypto.h>

#include "nethernet/status.h"
#include "security/crypto/digest.h"

/** @brief Imported HMAC key; the secret itself stays inside the crypto library. */
typedef struct nethernet_hmac_key {
    mbedtls_svc_key_id_t id; /**< Library key handle. */
    bool imported;           /**< True between import and destroy. */
} nethernet_hmac_key;

/**
 * @brief Imports a secret for HMAC-SHA1.
 *
 * @param key    Key to initialize.
 * @param secret Secret bytes; copied.
 * @param size   Secret length; at least one byte.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_hmac_key_import_sha1(nethernet_hmac_key *key, const void *secret, size_t size);

/**
 * @brief Computes the HMAC of a byte range.
 *
 * @param key     Imported key.
 * @param data    Bytes; may be null when @p size is zero.
 * @param size    Number of bytes.
 * @param out_mac Receives NETHERNET_SHA1_SIZE bytes.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_hmac_key_compute(const nethernet_hmac_key *key, const void *data, size_t size,
                                            uint8_t out_mac[NETHERNET_SHA1_SIZE]);

/**
 * @brief Checks an HMAC in constant time.
 *
 * @param key  Imported key.
 * @param data Bytes; may be null when @p size is zero.
 * @param size Number of bytes.
 * @param mac  Expected NETHERNET_SHA1_SIZE bytes.
 * @return True when @p mac matches.
 */
bool nethernet_hmac_key_verify(const nethernet_hmac_key *key, const void *data, size_t size,
                               const uint8_t mac[NETHERNET_SHA1_SIZE]);

/**
 * @brief Erases the key from the crypto library; calling it again does nothing.
 *
 * @param key Key.
 */
void nethernet_hmac_key_destroy(nethernet_hmac_key *key);

#endif /* NETHERNET_SECURITY_CRYPTO_HMAC_KEY_H */
