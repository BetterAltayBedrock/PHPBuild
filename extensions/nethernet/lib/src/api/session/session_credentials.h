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
 * @file session_credentials.h
 * @brief Credentials shared by the sessions of one listener or dialer: certificate, DTLS profile and SCTP cookie key.
 */

#ifndef NETHERNET_API_SESSION_SESSION_CREDENTIALS_H
#define NETHERNET_API_SESSION_SESSION_CREDENTIALS_H

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "core/concurrency/atomic.h"
#include "security/crypto/certificate.h"
#include "security/crypto/hmac_key.h"
#include "security/dtls/dtls_profile.h"

/** @brief Reference-counted credentials; every session holds one reference. */
typedef struct nethernet_session_credentials {
    nethernet_atomic_u32 references;      /**< Owners. */
    const nethernet_allocator *allocator; /**< Provider of this object. */
    nethernet_certificate *certificate;   /**< Self-signed DTLS certificate. */
    nethernet_dtls_profile *profile;      /**< DTLS configuration built on the certificate. */
    nethernet_hmac_key cookie_key;        /**< Secret of SCTP state cookies. */
} nethernet_session_credentials;

/**
 * @brief Creates credentials with a fresh certificate and cookie key; the caller holds one reference.
 *
 * @param allocator       Provider; must outlive the credentials.
 * @param out_credentials Receives the credentials, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_session_credentials_create(const nethernet_allocator *allocator,
                                                      nethernet_session_credentials **out_credentials);

/** @brief Adds a reference; any thread. */
void nethernet_session_credentials_retain(nethernet_session_credentials *credentials);

/** @brief Drops a reference and frees the credentials with the last one; any thread; null is ignored. */
void nethernet_session_credentials_release(nethernet_session_credentials *credentials);

#endif /* NETHERNET_API_SESSION_SESSION_CREDENTIALS_H */
