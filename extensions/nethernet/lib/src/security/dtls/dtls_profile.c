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
 * @file dtls_profile.c
 * @brief DTLS settings and credentials shared by every transport that uses one certificate.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/dtls/dtls_profile.h"

#include <stdalign.h>

#include "core/memory/allocation.h"

#define DTLS_PROFILE_HANDSHAKE_TIMEOUT_MINIMUM_MS 400u
#define DTLS_PROFILE_HANDSHAKE_TIMEOUT_MAXIMUM_MS 6400u

struct nethernet_dtls_profile {
    nethernet_allocator allocator;
    mbedtls_x509_crt chain;
    mbedtls_pk_context key;
    mbedtls_ssl_config client;
    mbedtls_ssl_config server;
};

static const int dtls_profile_ciphersuites[] = {
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256,
    0,
};

static const uint16_t dtls_profile_groups[] = {
    MBEDTLS_SSL_IANA_TLS_GROUP_X25519,
    MBEDTLS_SSL_IANA_TLS_GROUP_SECP256R1,
    0,
};

/* Peers are authenticated by the fingerprint from the SDP, so the chain itself is accepted as is. */
static int dtls_profile_accept_any_chain(void *context, mbedtls_x509_crt *certificate, const int depth, uint32_t *flags)
{
    (void)context;
    (void)certificate;
    (void)depth;
    *flags = 0;

    return 0;
}

static nethernet_status dtls_profile_configure(nethernet_dtls_profile *profile, mbedtls_ssl_config *config,
                                               const int endpoint)
{
    mbedtls_ssl_config_init(config);

    if (mbedtls_ssl_config_defaults(config, endpoint, MBEDTLS_SSL_TRANSPORT_DATAGRAM, MBEDTLS_SSL_PRESET_DEFAULT) !=
        0) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    mbedtls_ssl_conf_min_tls_version(config, MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_max_tls_version(config, MBEDTLS_SSL_VERSION_TLS1_2);
    /* OPTIONAL still requests and validates the peer certificate without a CA chain; the transport
       then rejects any session whose peer certificate is missing or has another fingerprint. */
    mbedtls_ssl_conf_authmode(config, MBEDTLS_SSL_VERIFY_OPTIONAL);
    mbedtls_ssl_conf_verify(config, dtls_profile_accept_any_chain, NULL);
    mbedtls_ssl_conf_ciphersuites(config, dtls_profile_ciphersuites);
    mbedtls_ssl_conf_groups(config, dtls_profile_groups);
    mbedtls_ssl_conf_handshake_timeout(config, DTLS_PROFILE_HANDSHAKE_TIMEOUT_MINIMUM_MS,
                                       DTLS_PROFILE_HANDSHAKE_TIMEOUT_MAXIMUM_MS);

    if (endpoint == MBEDTLS_SSL_IS_SERVER) {
        /* ICE has already proven the peer's address, so the cookie round trip is skipped. */
        mbedtls_ssl_conf_dtls_cookies(config, NULL, NULL, NULL);
    }

    return mbedtls_ssl_conf_own_cert(config, &profile->chain, &profile->key) == 0 ? NETHERNET_STATUS_OK
                                                                                  : NETHERNET_STATUS_CRYPTO_FAILURE;
}

nethernet_status nethernet_dtls_profile_create(const nethernet_allocator *allocator,
                                               const nethernet_certificate *certificate,
                                               nethernet_dtls_profile **out_profile)
{
    *out_profile = NULL;
    nethernet_dtls_profile *profile = nethernet_allocate_zeroed(allocator, sizeof(*profile),
                                                                alignof(nethernet_dtls_profile));

    if (profile == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    profile->allocator = *allocator;
    mbedtls_x509_crt_init(&profile->chain);
    mbedtls_pk_init(&profile->key);
    mbedtls_ssl_config_init(&profile->client);
    mbedtls_ssl_config_init(&profile->server);

    size_t der_size = 0;
    const uint8_t *der = nethernet_certificate_der(certificate, &der_size);
    nethernet_status status = NETHERNET_STATUS_CRYPTO_FAILURE;

    if (mbedtls_x509_crt_parse_der(&profile->chain, der, der_size) == 0 &&
        mbedtls_pk_wrap_psa(&profile->key, nethernet_certificate_key(certificate)) == 0) {
        status = dtls_profile_configure(profile, &profile->client, MBEDTLS_SSL_IS_CLIENT);

        if (status == NETHERNET_STATUS_OK) {
            status = dtls_profile_configure(profile, &profile->server, MBEDTLS_SSL_IS_SERVER);
        }
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_dtls_profile_destroy(profile);

        return status;
    }

    *out_profile = profile;

    return NETHERNET_STATUS_OK;
}

void nethernet_dtls_profile_destroy(nethernet_dtls_profile *profile)
{
    if (profile == NULL) {
        return;
    }

    mbedtls_ssl_config_free(&profile->client);
    mbedtls_ssl_config_free(&profile->server);
    mbedtls_pk_free(&profile->key);
    mbedtls_x509_crt_free(&profile->chain);
    const nethernet_allocator allocator = profile->allocator;
    nethernet_release(&allocator, profile, sizeof(*profile));
}

const mbedtls_ssl_config *nethernet_dtls_profile_config(const nethernet_dtls_profile *profile, const bool server)
{
    return server ? &profile->server : &profile->client;
}
