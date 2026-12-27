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
 * @file tls_profile.h
 * @brief TLS configuration shared by many streams: a server certificate and key, or the trust anchors of a client.
 */

#ifndef NETHERNET_SECURITY_TLS_TLS_PROFILE_H
#define NETHERNET_SECURITY_TLS_TLS_PROFILE_H

#include <stdbool.h>
#include <stddef.h>

#include <mbedtls/ssl.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Opaque profile. */
typedef struct nethernet_tls_profile nethernet_tls_profile;

/**
 * @brief Creates a server profile from a PEM certificate chain and its private key.
 *
 * @param allocator       Provider; must outlive the profile.
 * @param certificate     PEM certificates, leaf first.
 * @param certificate_size Text size.
 * @param key             PEM private key, unencrypted.
 * @param key_size        Text size.
 * @param out_profile     Receives the profile, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT for unparsable PEM, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_tls_profile_create_server(const nethernet_allocator *allocator, const char *certificate,
                                                     size_t certificate_size, const char *key, size_t key_size,
                                                     nethernet_tls_profile **out_profile);

/**
 * @brief Creates a client profile that verifies servers against trust anchors and their host names.
 *
 * @param allocator     Provider; must outlive the profile.
 * @param anchors       PEM certificates of the trusted authorities, or null for those the system trusts.
 * @param anchors_size  Text size.
 * @param out_profile   Receives the profile, or null on failure.
 * @return The statuses of nethernet_tls_profile_create_server(), or NETHERNET_STATUS_SYSTEM_FAILURE when the system
 *         offers no authority.
 */
nethernet_status nethernet_tls_profile_create_client(const nethernet_allocator *allocator, const char *anchors,
                                                     size_t anchors_size, nethernet_tls_profile **out_profile);

/**
 * @brief Creates a server profile for DTLS 1.2 from a PEM certificate chain and its private key.
 *
 * It answers without the cookie exchange, so it suits peers whose address is already proven.
 *
 * @return The statuses of nethernet_tls_profile_create_server().
 */
nethernet_status nethernet_tls_profile_create_datagram_server(const nethernet_allocator *allocator,
                                                              const char *certificate, size_t certificate_size,
                                                              const char *key, size_t key_size,
                                                              nethernet_tls_profile **out_profile);

/**
 * @brief Creates a client profile for DTLS 1.2 that verifies servers as nethernet_tls_profile_create_client() does.
 *
 * @return The statuses of nethernet_tls_profile_create_client().
 */
nethernet_status nethernet_tls_profile_create_datagram_client(const nethernet_allocator *allocator, const char *anchors,
                                                              size_t anchors_size, nethernet_tls_profile **out_profile);

/** @brief Tells whether a profile is for datagrams (DTLS) instead of a stream (TLS). Any thread. */
bool nethernet_tls_profile_is_datagram(const nethernet_tls_profile *profile);

/**
 * @brief Adds a holder of the profile; each holder ends with nethernet_tls_profile_destroy(). Any thread.
 *
 * @param profile Profile; null is ignored.
 */
void nethernet_tls_profile_retain(nethernet_tls_profile *profile);

/**
 * @brief Adds a holder that received the profile read-only, as a stream does; it ends with
 * nethernet_tls_profile_destroy(). Any thread.
 *
 * @param profile Profile.
 * @return The same profile, owned by the new holder.
 */
nethernet_tls_profile *nethernet_tls_profile_share(const nethernet_tls_profile *profile);

/**
 * @brief Drops one holder and frees the profile with the last one; null is ignored. Streams hold the profile they
 * were created with, so the creator may let go of it while they are open.
 */
void nethernet_tls_profile_destroy(nethernet_tls_profile *profile);

/** @brief Returns the Mbed TLS configuration. */
const mbedtls_ssl_config *nethernet_tls_profile_config(const nethernet_tls_profile *profile);

/** @brief Returns true for server profiles. */
bool nethernet_tls_profile_is_server(const nethernet_tls_profile *profile);

#endif /* NETHERNET_SECURITY_TLS_TLS_PROFILE_H */
