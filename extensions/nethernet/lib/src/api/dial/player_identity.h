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
 * @file player_identity.h
 * @brief Player identity placed in offers: the service token when one is given, a self-signed token otherwise.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_DIAL_PLAYER_IDENTITY_H
#define NETHERNET_API_DIAL_PLAYER_IDENTITY_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "security/crypto/digest.h"

/**
 * @brief Builds the value of a=identity for an offer.
 *
 * @param allocator   Provider of the result and of temporary buffers.
 * @param token       Multiplayer token of the authentication service, or null for a self-signed identity.
 * @param key         Private scalar of the key named by the token, or null to generate one (self-signed only).
 * @param domain      Issuer of the token; ignored for a self-signed identity.
 * @param fingerprint SHA-256 fingerprint of the DTLS certificate in the offer.
 * @param out_text    Receives the terminated text, to release with nethernet_player_identity_release().
 * @param out_size    Receives its length without terminator.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_player_identity_build(const nethernet_allocator *allocator, const char *token,
                                                 const uint8_t *key, const char *domain,
                                                 const uint8_t fingerprint[NETHERNET_SHA256_SIZE], char **out_text,
                                                 size_t *out_size);

/** @brief Releases a text built by nethernet_player_identity_build(); null is ignored. */
void nethernet_player_identity_release(const nethernet_allocator *allocator, char *text, size_t size);

#endif /* NETHERNET_API_DIAL_PLAYER_IDENTITY_H */
