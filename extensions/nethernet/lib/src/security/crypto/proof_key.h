/*
 * Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file proof_key.h
 * @brief P-256 key pair that signs requests with ES256, the proof-of-possession key of Xbox Live devices.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
