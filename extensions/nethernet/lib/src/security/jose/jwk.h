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
 * @file jwk.h
 * @brief JSON Web Keys (RFC 7517): public keys read from JSON and the public part of the host key written as JSON.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_JOSE_JWK_H
#define NETHERNET_SECURITY_JOSE_JWK_H

#include <stddef.h>

#include "nethernet/status.h"
#include "core/json/json_reader.h"
#include "core/json/json_writer.h"
#include "security/crypto/digest.h"
#include "security/crypto/ec_public_point.h"
#include "security/crypto/signing_key.h"
#include "security/crypto/verification_key.h"

/**
 * @brief Imports the public key described by a JWK object.
 *
 * Supports EC keys on P-256 and P-384 and RSA keys. The optional "alg" member must agree with the key.
 *
 * @param document Document holding the JWK.
 * @param object   Index of the JWK object.
 * @param out      Receives the key.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, NETHERNET_STATUS_INVALID_ARGUMENT for unsupported keys, or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_jwk_import(const nethernet_json_document *document, size_t object,
                                      nethernet_verification_key *out);

/**
 * @brief Reads the point of an EC JWK on P-256 or P-384.
 *
 * @param document Document holding the JWK.
 * @param object   Index of the JWK object.
 * @param out      Receives the point.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED or NETHERNET_STATUS_INVALID_ARGUMENT for other curves.
 */
nethernet_status nethernet_jwk_read_ec_point(const nethernet_json_document *document, size_t object,
                                             nethernet_ec_public_point *out);

/**
 * @brief Writes a point as a JWK object with sorted members: crv, kty, x, y.
 *
 * @param writer Writer positioned where a value is expected.
 * @param point  Point.
 */
void nethernet_jwk_write_point(nethernet_json_writer *writer, const nethernet_ec_public_point *point);

/**
 * @brief Computes the RFC 7638 SHA-256 thumbprint of an EC key.
 *
 * @param point Point.
 * @param out   Receives the thumbprint.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_jwk_ec_thumbprint(const nethernet_ec_public_point *point,
                                             uint8_t out[NETHERNET_SHA256_SIZE]);

/**
 * @brief Writes the public part of a P-384 key as a JWK object with sorted members: crv, kty, x, y.
 *
 * @param writer Writer positioned where a value is expected.
 * @param key    Key.
 */
void nethernet_jwk_write_public(nethernet_json_writer *writer, const nethernet_signing_key *key);

#endif /* NETHERNET_SECURITY_JOSE_JWK_H */
