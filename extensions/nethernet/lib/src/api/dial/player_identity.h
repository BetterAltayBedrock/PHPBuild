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
 * @file player_identity.h
 * @brief Player identity placed in offers: the service token when one is given, a self-signed token otherwise.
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
