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
 * @file dtls_profile.h
 * @brief DTLS settings and credentials shared by every transport that uses one certificate.
 */

#ifndef NETHERNET_SECURITY_DTLS_DTLS_PROFILE_H
#define NETHERNET_SECURITY_DTLS_DTLS_PROFILE_H

#include <stdbool.h>

#include <mbedtls/ssl.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "security/crypto/certificate.h"

/**
 * @brief Client and server configurations built around one certificate.
 *
 * DTLS 1.2 with ECDHE-ECDSA and AEAD ciphers only, mutual authentication by certificate
 * fingerprint, no cookie exchange. Read-only after creation, so transports on every worker may
 * share it.
 */
typedef struct nethernet_dtls_profile nethernet_dtls_profile;

/**
 * @brief Creates a profile.
 *
 * @param allocator   Provider of the profile; must outlive it.
 * @param certificate Local certificate; must outlive the profile.
 * @param out_profile Receives the profile, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_dtls_profile_create(const nethernet_allocator *allocator,
                                               const nethernet_certificate *certificate,
                                               nethernet_dtls_profile **out_profile);

/**
 * @brief Frees a profile no transport uses any more.
 *
 * @param profile Profile; null is ignored.
 */
void nethernet_dtls_profile_destroy(nethernet_dtls_profile *profile);

/**
 * @brief Returns the configuration for one side of the handshake.
 *
 * @param profile Profile.
 * @param server  True for the server (passive) side.
 * @return Configuration, valid while the profile exists.
 */
const mbedtls_ssl_config *nethernet_dtls_profile_config(const nethernet_dtls_profile *profile, bool server);

#endif /* NETHERNET_SECURITY_DTLS_DTLS_PROFILE_H */
