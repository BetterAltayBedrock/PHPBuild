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
 * @file certificate.h
 * @brief Self-signed ECDSA P-256 certificate that authenticates the DTLS side of a session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_CERTIFICATE_H
#define NETHERNET_SECURITY_CRYPTO_CERTIFICATE_H

#include <stddef.h>
#include <stdint.h>

#include <psa/crypto.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "security/crypto/digest.h"

/**
 * @brief Certificate and its private key.
 *
 * Peers authenticate the certificate by the SHA-256 fingerprint exchanged in the SDP, so the
 * certificate carries no meaningful identity. It is immutable after creation and may be shared by
 * every session of a listener across threads.
 */
typedef struct nethernet_certificate nethernet_certificate;

/**
 * @brief Generates a key pair and a self-signed certificate for it.
 *
 * @param allocator       Provider of the certificate record; must outlive the certificate.
 * @param out_certificate Receives the certificate, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 * @note Requires nethernet_crypto_library_acquire().
 */
nethernet_status nethernet_certificate_create_self_signed(const nethernet_allocator *allocator,
                                                          nethernet_certificate **out_certificate);

/**
 * @brief Returns the DER encoding of the certificate.
 *
 * @param certificate Certificate.
 * @param out_size    Receives the size of the encoding.
 * @return Encoding, valid while the certificate exists.
 */
const uint8_t *nethernet_certificate_der(const nethernet_certificate *certificate, size_t *out_size);

/**
 * @brief Returns the SHA-256 digest of the DER encoding, as announced in the SDP.
 *
 * @param certificate Certificate.
 * @return NETHERNET_SHA256_SIZE bytes, valid while the certificate exists.
 */
const uint8_t *nethernet_certificate_fingerprint(const nethernet_certificate *certificate);

/**
 * @brief Returns the crypto library handle of the private key, for the DTLS engine.
 *
 * @param certificate Certificate.
 * @return Key handle usable for ECDSA signatures with any hash.
 */
mbedtls_svc_key_id_t nethernet_certificate_key(const nethernet_certificate *certificate);

/**
 * @brief Erases the private key and frees the certificate.
 *
 * @param certificate Certificate; null is ignored.
 */
void nethernet_certificate_destroy(nethernet_certificate *certificate);

#endif /* NETHERNET_SECURITY_CRYPTO_CERTIFICATE_H */
