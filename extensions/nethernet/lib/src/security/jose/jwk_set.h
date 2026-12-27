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
 * @file jwk_set.h
 * @brief Set of public keys identified by "kid", read from a JWK Set document (RFC 7517 section 5).
 */

#ifndef NETHERNET_SECURITY_JOSE_JWK_SET_H
#define NETHERNET_SECURITY_JOSE_JWK_SET_H

#include <stddef.h>

#include "nethernet/status.h"
#include "security/crypto/verification_key.h"
#include "security/jose/jws.h"

#define NETHERNET_JWK_SET_LIMIT 16u /**< Keys kept from one document. */

/** @brief One key of the set. */
typedef struct nethernet_jwk_set_entry {
    char key_id[NETHERNET_JWS_KEY_ID_LIMIT + 1]; /**< Value of "kid"; may be empty. */
    nethernet_verification_key key;              /**< Imported key. */
} nethernet_jwk_set_entry;

/** @brief Key set. */
typedef struct nethernet_jwk_set {
    size_t count;                                             /**< Entries used. */
    nethernet_jwk_set_entry entries[NETHERNET_JWK_SET_LIMIT]; /**< Keys. */
} nethernet_jwk_set;

/**
 * @brief Imports the supported keys of a JWK Set; unsupported or malformed keys are skipped.
 *
 * @param set  Set to fill; it is emptied first.
 * @param text Document text.
 * @param size Document size.
 * @return NETHERNET_STATUS_OK when at least one key was imported, NETHERNET_STATUS_MALFORMED otherwise, or
 *         NETHERNET_STATUS_LIMIT_REACHED when the document is too large to index.
 */
nethernet_status nethernet_jwk_set_load(nethernet_jwk_set *set, const char *text, size_t size);

/**
 * @brief Finds the key for a JWS header.
 *
 * An entry with the same algorithm and identifier wins; otherwise an entry or a header without identifier
 * matches any identifier.
 *
 * @param set    Set.
 * @param header Header with the algorithm and key identifier.
 * @return Key, or null when none has that identifier and algorithm.
 */
const nethernet_verification_key *nethernet_jwk_set_find(const nethernet_jwk_set *set,
                                                         const nethernet_jws_header *header);

/**
 * @brief Finds the key a JWS header names: same algorithm and same identifier, without any other match.
 *
 * @param set    Set.
 * @param header Header with the algorithm and key identifier.
 * @return Key, or null when the header names none or the set does not hold it.
 */
const nethernet_verification_key *nethernet_jwk_set_find_named(const nethernet_jwk_set *set,
                                                               const nethernet_jws_header *header);

/** @brief Releases every key. */
void nethernet_jwk_set_clear(nethernet_jwk_set *set);

#endif /* NETHERNET_SECURITY_JOSE_JWK_SET_H */
