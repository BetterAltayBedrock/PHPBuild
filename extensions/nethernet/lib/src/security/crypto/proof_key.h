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
 * @file proof_key.h
 * @brief P-256 key pair that signs requests with ES256, the proof-of-possession key of Xbox Live devices.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_PROOF_KEY_H
#define NETHERNET_SECURITY_CRYPTO_PROOF_KEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <psa/crypto.h>

#include "nethernet/status.h"
#include "security/crypto/ec_public_point.h"

#define NETHERNET_PROOF_KEY_SIGNATURE_SIZE 64u /**< Signature as r followed by s. */

/** @brief Key pair. */
typedef struct nethernet_proof_key {
    mbedtls_svc_key_id_t id;         /**< Library key handle. */
    bool loaded;                     /**< True between creation and destroy. */
    nethernet_ec_public_point point; /**< Public point. */
} nethernet_proof_key;

/**
 * @brief Generates a key pair.
 *
 * @param key Key to fill.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_proof_key_generate(nethernet_proof_key *key);

/**
 * @brief Signs a message with ECDSA over SHA-256.
 *
 * @param key  Key.
 * @param data Message.
 * @param size Message size.
 * @param out  Receives r and s.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_proof_key_sign(const nethernet_proof_key *key, const void *data, size_t size,
                                          uint8_t out[NETHERNET_PROOF_KEY_SIGNATURE_SIZE]);

/** @brief Releases the key; unloaded keys are ignored. */
void nethernet_proof_key_destroy(nethernet_proof_key *key);

#endif /* NETHERNET_SECURITY_CRYPTO_PROOF_KEY_H */
