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
 * @file tls_profile.c
 * @brief TLS configuration shared by many streams.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/tls/tls_profile.h"

#include <stdint.h>
#include <string.h>

#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>

#include "core/concurrency/atomic.h"
#include "core/memory/allocation.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/secure_zero.h"
#include "security/tls/system_trust_anchors/system_trust_anchors.h"

/* Retransmission of a DTLS handshake flight: first wait and longest wait. */
#define TLS_PROFILE_FLIGHT_TIMEOUT_MINIMUM_MS 400u
#define TLS_PROFILE_FLIGHT_TIMEOUT_MAXIMUM_MS 6400u

struct nethernet_tls_profile {
    const nethernet_allocator *allocator;
    nethernet_atomic_u32 references;
    bool server;
    bool datagram;
    mbedtls_ssl_config config;
    mbedtls_x509_crt chain;
    mbedtls_pk_context key;
};

/* PEM certificate chain and private key of a server. */
typedef struct tls_profile_identity {
    const char *certificate;
    size_t certificate_size;
    const char *key;
    size_t key_size;
} tls_profile_identity;

static nethernet_tls_profile *tls_profile_allocate(const nethernet_allocator *allocator, const bool server,
                                                   const bool datagram)
{
    if (nethernet_crypto_library_acquire() != NETHERNET_STATUS_OK) {
        return NULL;
    }

    nethernet_tls_profile *profile = nethernet_allocate_zeroed(allocator, sizeof(*profile),
                                                               _Alignof(nethernet_tls_profile));

    if (profile != NULL) {
        profile->allocator = allocator;
        profile->server = server;
        profile->datagram = datagram;
        nethernet_atomic_u32_store(&profile->references, 1);
        mbedtls_ssl_config_init(&profile->config);
        mbedtls_x509_crt_init(&profile->chain);
        mbedtls_pk_init(&profile->key);
    }

    return profile;
}

/* PEM parsing needs a terminated copy whose length includes the terminator. */
static int tls_profile_parse_chain(const nethernet_allocator *allocator, mbedtls_x509_crt *chain, const char *text,
                                   const size_t size)
{
    uint8_t *copy = nethernet_allocate(allocator, size + 1, 1);

    if (copy == NULL) {
        return -1;
    }

    memcpy(copy, text, size);
    copy[size] = 0;
    const int result = mbedtls_x509_crt_parse(chain, copy, size + 1);
    nethernet_release(allocator, copy, size + 1);

    return result;
}

static int tls_profile_parse_key(const nethernet_allocator *allocator, mbedtls_pk_context *key, const char *text,
                                 const size_t size)
{
    uint8_t *copy = nethernet_allocate(allocator, size + 1, 1);

    if (copy == NULL) {
        return -1;
    }

    memcpy(copy, text, size);
    copy[size] = 0;
    const int result = mbedtls_pk_parse_key(key, copy, size + 1, NULL, 0);
    nethernet_secure_zero(copy, size + 1);
    nethernet_release(allocator, copy, size + 1);

    return result;
}

static nethernet_status tls_profile_defaults(nethernet_tls_profile *profile)
{
    const int endpoint = profile->server ? MBEDTLS_SSL_IS_SERVER : MBEDTLS_SSL_IS_CLIENT;

    const int transport = profile->datagram ? MBEDTLS_SSL_TRANSPORT_DATAGRAM : MBEDTLS_SSL_TRANSPORT_STREAM;

    if (mbedtls_ssl_config_defaults(&profile->config, endpoint, transport, MBEDTLS_SSL_PRESET_DEFAULT) != 0) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    mbedtls_ssl_conf_min_tls_version(&profile->config, MBEDTLS_SSL_VERSION_TLS1_2);

    if (profile->datagram) {
        /* DTLS 1.2 is the datagram version the library implements. */
        mbedtls_ssl_conf_max_tls_version(&profile->config, MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_handshake_timeout(&profile->config, TLS_PROFILE_FLIGHT_TIMEOUT_MINIMUM_MS,
                                           TLS_PROFILE_FLIGHT_TIMEOUT_MAXIMUM_MS);

        if (profile->server) {
            /* The datagram server of the library answers peers whose address a relay exchange already proved. */
            mbedtls_ssl_conf_dtls_cookies(&profile->config, NULL, NULL, NULL);
        }
    }

    return NETHERNET_STATUS_OK;
}

static nethernet_status tls_profile_create_server(const nethernet_allocator *allocator,
                                                  const tls_profile_identity *identity, const bool datagram,
                                                  nethernet_tls_profile **out_profile)
{
    const char *const certificate = identity->certificate;
    const char *const key = identity->key;
    const size_t certificate_size = identity->certificate_size;
    const size_t key_size = identity->key_size;

    *out_profile = NULL;

    if (certificate == NULL || key == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_tls_profile *profile = tls_profile_allocate(allocator, true, datagram);

    if (profile == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_status status = NETHERNET_STATUS_INVALID_ARGUMENT;

    if (tls_profile_parse_chain(allocator, &profile->chain, certificate, certificate_size) == 0 &&
        tls_profile_parse_key(allocator, &profile->key, key, key_size) == 0) {
        status = tls_profile_defaults(profile);
    }

    if (status == NETHERNET_STATUS_OK &&
        mbedtls_ssl_conf_own_cert(&profile->config, &profile->chain, &profile->key) != 0) {
        status = NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tls_profile_destroy(profile);

        return status;
    }

    *out_profile = profile;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tls_profile_create_server(const nethernet_allocator *allocator, const char *certificate,
                                                     const size_t certificate_size, const char *key,
                                                     const size_t key_size, nethernet_tls_profile **out_profile)
{
    const tls_profile_identity identity = {
        .certificate = certificate,
        .certificate_size = certificate_size,
        .key = key,
        .key_size = key_size,
    };

    return tls_profile_create_server(allocator, &identity, false, out_profile);
}

nethernet_status nethernet_tls_profile_create_datagram_server(const nethernet_allocator *allocator,
                                                              const char *certificate, const size_t certificate_size,
                                                              const char *key, const size_t key_size,
                                                              nethernet_tls_profile **out_profile)
{
    const tls_profile_identity identity = {
        .certificate = certificate,
        .certificate_size = certificate_size,
        .key = key,
        .key_size = key_size,
    };

    return tls_profile_create_server(allocator, &identity, true, out_profile);
}

static nethernet_status tls_profile_create_client(const nethernet_allocator *allocator, const char *anchors,
                                                  const size_t anchors_size, const bool datagram,
                                                  nethernet_tls_profile **out_profile)
{
    *out_profile = NULL;

    nethernet_tls_profile *profile = tls_profile_allocate(allocator, false, datagram);

    if (profile == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_status status = NETHERNET_STATUS_INVALID_ARGUMENT;

    if (anchors == NULL) {
        status = nethernet_system_trust_anchors_load(allocator, &profile->chain);
    } else if (tls_profile_parse_chain(allocator, &profile->chain, anchors, anchors_size) >= 0 &&
               profile->chain.raw.len > 0) {
        status = NETHERNET_STATUS_OK;
    }

    if (status == NETHERNET_STATUS_OK) {
        status = tls_profile_defaults(profile);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tls_profile_destroy(profile);

        return status;
    }

    mbedtls_ssl_conf_authmode(&profile->config, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&profile->config, &profile->chain, NULL);
    *out_profile = profile;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tls_profile_create_client(const nethernet_allocator *allocator, const char *anchors,
                                                     const size_t anchors_size, nethernet_tls_profile **out_profile)
{
    return tls_profile_create_client(allocator, anchors, anchors_size, false, out_profile);
}

nethernet_status nethernet_tls_profile_create_datagram_client(const nethernet_allocator *allocator, const char *anchors,
                                                              const size_t anchors_size,
                                                              nethernet_tls_profile **out_profile)
{
    return tls_profile_create_client(allocator, anchors, anchors_size, true, out_profile);
}

bool nethernet_tls_profile_is_datagram(const nethernet_tls_profile *profile)
{
    return profile->datagram;
}

void nethernet_tls_profile_destroy(nethernet_tls_profile *profile)
{
    if (profile == NULL || nethernet_atomic_u32_fetch_sub(&profile->references, 1) > 1) {
        return;
    }

    mbedtls_ssl_config_free(&profile->config);
    mbedtls_x509_crt_free(&profile->chain);
    mbedtls_pk_free(&profile->key);
    nethernet_release(profile->allocator, profile, sizeof(*profile));
}

void nethernet_tls_profile_retain(nethernet_tls_profile *profile)
{
    if (profile != NULL) {
        (void)nethernet_atomic_u32_fetch_add(&profile->references, 1);
    }
}

nethernet_tls_profile *nethernet_tls_profile_share(const nethernet_tls_profile *profile)
{
    /* The count is the one part of a profile that changes after its creation. */
    nethernet_tls_profile *shared = (nethernet_tls_profile *)(uintptr_t)profile;
    nethernet_tls_profile_retain(shared);

    return shared;
}

const mbedtls_ssl_config *nethernet_tls_profile_config(const nethernet_tls_profile *profile)
{
    return &profile->config;
}

bool nethernet_tls_profile_is_server(const nethernet_tls_profile *profile)
{
    return profile->server;
}
