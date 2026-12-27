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
 * @file verification_key.h
 * @brief Public key that verifies JWS signatures: ES256, ES384 or RS256.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_VERIFICATION_KEY_H
#define NETHERNET_SECURITY_CRYPTO_VERIFICATION_KEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <psa/crypto.h>

#include "nethernet/status.h"

/** @brief Signature algorithm, named as in JOSE. */
typedef enum nethernet_signature_algorithm {
    NETHERNET_SIGNATURE_ES256 = 0, /**< ECDSA P-256 with SHA-256. */
    NETHERNET_SIGNATURE_ES384,     /**< ECDSA P-384 with SHA-384. */
    NETHERNET_SIGNATURE_RS256,     /**< RSASSA-PKCS1-v1_5 with SHA-256. */
} nethernet_signature_algorithm;

/** @brief Public key. */
typedef struct nethernet_verification_key {
    mbedtls_svc_key_id_t id;                 /**< Library key handle. */
    bool loaded;                             /**< True between import and destroy. */
    nethernet_signature_algorithm algorithm; /**< Only algorithm the key verifies. */
} nethernet_verification_key;

/**
 * @brief Imports an elliptic curve public key from its affine coordinates.
 *
 * @param key        Key to fill.
 * @param algorithm  NETHERNET_SIGNATURE_ES256 or NETHERNET_SIGNATURE_ES384, which fixes the curve.
 * @param x          Big-endian x coordinate.
 * @param y          Big-endian y coordinate.
 * @param size       Size of each coordinate: 32 or 48 bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, or NETHERNET_STATUS_CRYPTO_FAILURE for points off the
 * curve.
 */
nethernet_status nethernet_verification_key_import_ec(nethernet_verification_key *key,
                                                      nethernet_signature_algorithm algorithm, const uint8_t *x,
                                                      const uint8_t *y, size_t size);

/**
 * @brief Imports an RSA public key for RS256 from its modulus and exponent.
 *
 * @param key           Key to fill.
 * @param modulus       Big-endian modulus, 2048 to 4096 bits.
 * @param modulus_size  Modulus size.
 * @param exponent      Big-endian public exponent.
 * @param exponent_size Exponent size, at most 8 bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_verification_key_import_rsa(nethernet_verification_key *key, const uint8_t *modulus,
                                                       size_t modulus_size, const uint8_t *exponent,
                                                       size_t exponent_size);

/**
 * @brief Verifies a signature in JWS form: r and s concatenated for ECDSA, the plain signature for RSA.
 *
 * @param key            Key.
 * @param data           Signed data.
 * @param size           Data size.
 * @param signature      Signature.
 * @param signature_size Signature size.
 * @return True when the signature is valid.
 */
bool nethernet_verification_key_verify(const nethernet_verification_key *key, const void *data, size_t size,
                                       const uint8_t *signature, size_t signature_size);

/** @brief Releases the key; unloaded keys are ignored. */
void nethernet_verification_key_destroy(nethernet_verification_key *key);

#endif /* NETHERNET_SECURITY_CRYPTO_VERIFICATION_KEY_H */
