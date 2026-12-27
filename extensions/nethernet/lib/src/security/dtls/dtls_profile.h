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
 * @file dtls_profile.h
 * @brief DTLS settings and credentials shared by every transport that uses one certificate.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
