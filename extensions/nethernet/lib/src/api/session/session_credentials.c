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
 * @file session_credentials.c
 * @brief Credentials shared by the sessions of one listener or dialer.
 */

#include "api/session/session_credentials.h"

#include "core/memory/allocation.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/random.h"
#include "security/crypto/secure_zero.h"

static void session_credentials_free(nethernet_session_credentials *credentials)
{
    nethernet_dtls_profile_destroy(credentials->profile);
    nethernet_certificate_destroy(credentials->certificate);
    nethernet_hmac_key_destroy(&credentials->cookie_key);
    nethernet_release(credentials->allocator, credentials, sizeof(*credentials));
}

nethernet_status nethernet_session_credentials_create(const nethernet_allocator *allocator,
                                                      nethernet_session_credentials **out_credentials)
{
    *out_credentials = NULL;
    nethernet_status status = nethernet_crypto_library_acquire();

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_session_credentials *credentials =
        nethernet_allocate_zeroed(allocator, sizeof(*credentials), _Alignof(nethernet_session_credentials));

    if (credentials == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    credentials->allocator = allocator;
    nethernet_atomic_u32_store(&credentials->references, 1);
    uint8_t secret[32];
    status = nethernet_random_fill(secret, sizeof(secret));

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_hmac_key_import_sha1(&credentials->cookie_key, secret, sizeof(secret));
    }

    nethernet_secure_zero(secret, sizeof(secret));

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_certificate_create_self_signed(allocator, &credentials->certificate);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_dtls_profile_create(allocator, credentials->certificate, &credentials->profile);
    }

    if (status != NETHERNET_STATUS_OK) {
        session_credentials_free(credentials);

        return status;
    }

    *out_credentials = credentials;

    return NETHERNET_STATUS_OK;
}

void nethernet_session_credentials_retain(nethernet_session_credentials *credentials)
{
    nethernet_atomic_u32_fetch_add(&credentials->references, 1);
}

void nethernet_session_credentials_release(nethernet_session_credentials *credentials)
{
    if (credentials != NULL && nethernet_atomic_u32_fetch_sub(&credentials->references, 1) == 1) {
        session_credentials_free(credentials);
    }
}
