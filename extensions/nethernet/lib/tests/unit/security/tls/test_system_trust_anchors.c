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
 * @file test_system_trust_anchors.c
 * @brief Tests of the system trust anchors and the client profile built from them.
 */

#include <stdio.h>

#include "core/memory/default_allocator.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/tls/system_trust_anchors/system_trust_anchors.h"
#include "security/tls/tls_profile.h"
#include "unity.h"

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static bool system_has_bundle(void)
{
#ifdef _WIN32
    return true;
#else
    FILE *file = fopen("/etc/ssl/certs/ca-certificates.crt", "rb");

    if (file != NULL) {
        fclose(file);
    }

    return file != NULL;
#endif
}

static void test_system_store_is_loaded(void)
{
    if (!system_has_bundle()) {
        TEST_IGNORE_MESSAGE("no certificate bundle on this system");
    }

    mbedtls_x509_crt chain;
    mbedtls_x509_crt_init(&chain);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_system_trust_anchors_load(nethernet_default_allocator(), &chain));

    size_t count = 0;

    for (const mbedtls_x509_crt *entry = &chain; entry != NULL && entry->raw.len > 0; entry = entry->next) {
        ++count;
    }

    TEST_ASSERT_TRUE(count > 10);
    mbedtls_x509_crt_free(&chain);

    nethernet_tls_profile *profile = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_profile_create_client(nethernet_default_allocator(), NULL, 0, &profile));
    TEST_ASSERT_FALSE(nethernet_tls_profile_is_server(profile));
    nethernet_tls_profile_destroy(profile);
}

static void test_empty_anchor_text_is_refused(void)
{
    nethernet_tls_profile *profile = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_tls_profile_create_client(nethernet_default_allocator(), "", 0, &profile));
    TEST_ASSERT_NULL(profile);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_system_store_is_loaded);
    RUN_TEST(test_empty_anchor_text_is_refused);

    return UNITY_END();
}
