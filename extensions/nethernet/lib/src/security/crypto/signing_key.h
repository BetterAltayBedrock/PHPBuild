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
 * @file signing_key.h
 * @brief ECDSA P-384 key pair that signs with ES384, used as the long-lived host identity.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_SIGNING_KEY_H
#define NETHERNET_SECURITY_CRYPTO_SIGNING_KEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <psa/crypto.h>

#include "nethernet/status.h"
#include "security/crypto/ec_public_point.h"

#define NETHERNET_SIGNING_KEY_PRIVATE_SIZE    48u /**< Private scalar. */
#define NETHERNET_SIGNING_KEY_COORDINATE_SIZE 48u /**< Each affine coordinate of the public point. */
#define NETHERNET_SIGNING_KEY_SIGNATURE_SIZE  96u /**< Signature as r followed by s, the JWS form. */

/** @brief Key pair. */
typedef struct nethernet_signing_key {
    mbedtls_svc_key_id_t id;                          /**< Library key handle. */
    bool loaded;                                      /**< True between creation and destroy. */
    uint8_t x[NETHERNET_SIGNING_KEY_COORDINATE_SIZE]; /**< Public x coordinate. */
    uint8_t y[NETHERNET_SIGNING_KEY_COORDINATE_SIZE]; /**< Public y coordinate. */
} nethernet_signing_key;

/**
 * @brief Generates a new key pair.
 *
 * @param key Key to fill.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_signing_key_generate(nethernet_signing_key *key);

/**
 * @brief Loads a key pair from its private scalar.
 *
 * @param key     Key to fill.
 * @param scalar  Big-endian private scalar.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_CRYPTO_FAILURE for a scalar outside the curve order.
 */
nethernet_status nethernet_signing_key_import(nethernet_signing_key *key,
                                              const uint8_t scalar[NETHERNET_SIGNING_KEY_PRIVATE_SIZE]);

/**
 * @brief Exports the private scalar so the application can store the identity.
 *
 * @param key Key.
 * @param out Receives the big-endian scalar.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_signing_key_export(const nethernet_signing_key *key,
                                              uint8_t out[NETHERNET_SIGNING_KEY_PRIVATE_SIZE]);

/**
 * @brief Signs data with ECDSA over SHA-384.
 *
 * @param key  Key.
 * @param data Data.
 * @param size Data size.
 * @param out  Receives r and s, each 48 bytes.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_signing_key_sign(const nethernet_signing_key *key, const void *data, size_t size,
                                            uint8_t out[NETHERNET_SIGNING_KEY_SIGNATURE_SIZE]);

/**
 * @brief Returns the public point of the key.
 *
 * @param key Key.
 * @param out Receives the P-384 point.
 */
void nethernet_signing_key_public_point(const nethernet_signing_key *key, nethernet_ec_public_point *out);

/** @brief Erases and releases the key; unloaded keys are ignored. */
void nethernet_signing_key_destroy(nethernet_signing_key *key);

#endif /* NETHERNET_SECURITY_CRYPTO_SIGNING_KEY_H */
