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
 * @file jws.h
 * @brief JSON Web Signatures in compact form (RFC 7515), including detached payloads (appendix F).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_JOSE_JWS_H
#define NETHERNET_SECURITY_JOSE_JWS_H

#include <stdbool.h>
#include <stddef.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "core/encoding/text_output.h"
#include "security/crypto/signing_key.h"
#include "security/crypto/verification_key.h"

#define NETHERNET_JWS_HEADER_LIMIT 1024u /**< Largest decoded header. */
#define NETHERNET_JWS_KEY_ID_LIMIT 128u  /**< Longest "kid" value. */

/** @brief The three base64url segments of a compact JWS; they point into the parsed text. */
typedef struct nethernet_jws_parts {
    const char *header;    /**< Encoded header. */
    size_t header_size;    /**< Its size. */
    const char *payload;   /**< Encoded payload; empty when detached. */
    size_t payload_size;   /**< Its size. */
    const char *signature; /**< Encoded signature. */
    size_t signature_size; /**< Its size. */
} nethernet_jws_parts;

/** @brief Values read from the protected header. */
typedef struct nethernet_jws_header {
    nethernet_signature_algorithm algorithm;     /**< Value of "alg". */
    char key_id[NETHERNET_JWS_KEY_ID_LIMIT + 1]; /**< Value of "kid", or empty. */
} nethernet_jws_header;

/**
 * @brief Splits a compact JWS into its segments.
 *
 * @param text Compact form.
 * @param size Text size.
 * @param out  Receives the segments.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when there are not exactly three segments.
 */
nethernet_status nethernet_jws_split(const char *text, size_t size, nethernet_jws_parts *out);

/**
 * @brief Decodes the header and reads "alg" and "kid".
 *
 * @param parts Segments.
 * @param out   Receives the values.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, or NETHERNET_STATUS_INVALID_ARGUMENT for algorithms other
 * than
 *         ES256, ES384 and RS256, including "none".
 */
nethernet_status nethernet_jws_read_header(const nethernet_jws_parts *parts, nethernet_jws_header *out);

/**
 * @brief Verifies the signature over the header and an encoded payload.
 *
 * @param allocator       Provider of the temporary signing input.
 * @param parts           Segments.
 * @param encoded_payload Base64url payload; for a detached JWS the caller encodes the payload it expects.
 * @param payload_size    Its size.
 * @param key             Key; its algorithm must equal the header's.
 * @return True when the signature is valid.
 */
bool nethernet_jws_verify(const nethernet_allocator *allocator, const nethernet_jws_parts *parts,
                          const char *encoded_payload, size_t payload_size, const nethernet_verification_key *key);

/**
 * @brief Decodes the payload segment.
 *
 * @param parts    Segments.
 * @param buffer   Destination; a terminator is written after the payload.
 * @param capacity Destination size.
 * @param out_size Receives the payload size.
 * @return False for invalid base64url or a small destination.
 */
bool nethernet_jws_decode_payload(const nethernet_jws_parts *parts, char *buffer, size_t capacity, size_t *out_size);

/**
 * @brief Signs a payload with ES384 and writes the compact form.
 *
 * @param allocator    Provider of the temporary signing input.
 * @param key          Signing key.
 * @param header_json  Protected header JSON, for example {"alg":"ES384"}.
 * @param payload      Payload bytes.
 * @param payload_size Payload size.
 * @param detached     Leave the payload segment empty.
 * @param output Destination and where its length is reported; no buffer measures.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_BUFFER_TOO_SMALL, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_jws_sign(const nethernet_allocator *allocator, const nethernet_signing_key *key,
                                    const char *header_json, const void *payload, size_t payload_size, bool detached,
                                    nethernet_text_output output);

#endif /* NETHERNET_SECURITY_JOSE_JWS_H */
