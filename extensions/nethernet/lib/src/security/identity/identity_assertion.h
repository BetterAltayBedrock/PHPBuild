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
 * @file identity_assertion.h
 * @brief The a=identity attribute of NetherNet endpoint signaling, bound to the DTLS fingerprint.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_IDENTITY_IDENTITY_ASSERTION_H
#define NETHERNET_SECURITY_IDENTITY_IDENTITY_ASSERTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "core/encoding/text_output.h"
#include "security/crypto/digest.h"
#include "security/crypto/signing_key.h"
#include "security/jose/jwk_set.h"

#define NETHERNET_IDENTITY_TEXT_LIMIT 16384u /**< Longest attribute value accepted. */

/** @brief Audience of the tokens the authentication service issues for multiplayer sessions. */
#define NETHERNET_IDENTITY_MULTIPLAYER_AUDIENCE "api://auth-minecraft-services/multiplayer"

/** @brief Domain the game names in identities of players signed in to no service. */
#define NETHERNET_IDENTITY_OFFLINE_DOMAIN "https://authorization.franchise.minecraft-services.net/"

/** @brief Who signed a player token. */
typedef enum nethernet_player_identity_kind {
    NETHERNET_PLAYER_IDENTITY_SERVICE = 0, /**< A key of the authentication service. */
    NETHERNET_PLAYER_IDENTITY_SELF_SIGNED, /**< The player's own key; the player is signed in to no service. */
} nethernet_player_identity_kind;

/** @brief Expectations for player tokens signed by the authentication service. */
typedef struct nethernet_player_check {
    const nethernet_jwk_set *service_keys; /**< Keys of the service, or null when none are known yet. */
    const char *issuer;                    /**< Required "iss", compared without a trailing slash; null skips it. */
    const char *audience;                  /**< Required "aud" entry; null skips it. */
    int64_t now_seconds;                   /**< Current Unix time. */
    int64_t leeway_seconds;                /**< Clock skew tolerated on "exp" and "nbf". */
    bool service_only; /**< Accept no self-signed token; one that names no service key is refused without checking any
                            signature. */
} nethernet_player_check;

/**
 * @brief Creates the identity of a host: a self-signed token carrying the host key as a JWK "cpk" and a detached
 * signature over the fingerprint.
 *
 * @param allocator        Provider of temporary buffers.
 * @param key              Long-lived host key.
 * @param fingerprint      SHA-256 fingerprint of the DTLS certificate in the answer.
 * @param domain           Value of "idp.domain"; shown to players as untrusted text over plain HTTP.
 * @param now_seconds      Current Unix time, written as "iat".
 * @param lifetime_seconds Validity, written as "exp" relative to @p now_seconds.
 * @param output Destination and where its length is reported; no buffer measures.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_BUFFER_TOO_SMALL, NETHERNET_STATUS_INVALID_ARGUMENT,
 *         NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_identity_create_host(const nethernet_allocator *allocator, const nethernet_signing_key *key,
                                                const uint8_t fingerprint[NETHERNET_SHA256_SIZE], const char *domain,
                                                int64_t now_seconds, int64_t lifetime_seconds,
                                                nethernet_text_output output);

/**
 * @brief Creates the identity of a player from a token issued by the authentication service.
 *
 * @param allocator   Provider of temporary buffers.
 * @param token       Token whose "cpk" claim is the public part of @p key.
 * @param key         Key of the player.
 * @param fingerprint SHA-256 fingerprint of the DTLS certificate in the offer.
 * @param domain      Issuer of the token.
 * @param output Destination and where its length is reported; no buffer measures.
 * @return The statuses of nethernet_identity_create_host().
 */
nethernet_status nethernet_identity_create_player(const nethernet_allocator *allocator, const char *token,
                                                  const nethernet_signing_key *key,
                                                  const uint8_t fingerprint[NETHERNET_SHA256_SIZE], const char *domain,
                                                  nethernet_text_output output);

/**
 * @brief Creates the identity of a player signed in to no service: a token self-signed by @p key, valid for one
 * minute, whose "cpk" is the base64 DER form of the key.
 *
 * @param allocator   Provider of temporary buffers.
 * @param key         Key of the player.
 * @param fingerprint SHA-256 fingerprint of the DTLS certificate in the offer.
 * @param now_seconds Current Unix time.
 * @param output Destination and where its length is reported; no buffer measures.
 * @return The statuses of nethernet_identity_create_host().
 */
nethernet_status nethernet_identity_create_offline_player(const nethernet_allocator *allocator,
                                                          const nethernet_signing_key *key,
                                                          const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                                          int64_t now_seconds, nethernet_text_output output);

/**
 * @brief Verifies a host identity: token self-signed by its "cpk", given as a JWK or as base64 DER, and fingerprint
 * signed by the same key. The validity times of host tokens are not enforced, as in the game.
 *
 * @param allocator      Provider of temporary buffers.
 * @param text           Attribute value.
 * @param size           Value size.
 * @param fingerprint    SHA-256 fingerprint of the answer.
 * @param out_thumbprint Receives the RFC 7638 SHA-256 thumbprint of the host key, the value to pin.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, NETHERNET_STATUS_IDENTITY_REJECTED or
 *         NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_identity_verify_host(const nethernet_allocator *allocator, const char *text, size_t size,
                                                const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                                uint8_t out_thumbprint[NETHERNET_SHA256_SIZE]);

/**
 * @brief Verifies a player identity: a token signed by a service key and meeting @p check, or self-signed by its
 * "cpk"; in both cases the fingerprint must be signed by "cpk". A token that names a key of the service is judged by
 * that key alone.
 *
 * @param allocator       Provider of temporary buffers.
 * @param text            Attribute value.
 * @param size            Value size.
 * @param fingerprint     SHA-256 fingerprint of the offer.
 * @param check           Expectations for service tokens.
 * @param out_kind        Receives who signed the token.
 * @param claims_output   Receives the token claims as JSON text, terminated, and their length.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, NETHERNET_STATUS_IDENTITY_REJECTED,
 *         NETHERNET_STATUS_WOULD_BLOCK when the token may be signed by a service key @p check does not hold,
 *         NETHERNET_STATUS_BUFFER_TOO_SMALL or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_identity_verify_player(const nethernet_allocator *allocator, const char *text, size_t size,
                                                  const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                                  const nethernet_player_check *check,
                                                  nethernet_player_identity_kind *out_kind,
                                                  nethernet_text_output claims_output);

#endif /* NETHERNET_SECURITY_IDENTITY_IDENTITY_ASSERTION_H */
