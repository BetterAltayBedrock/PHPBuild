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
 * @file test_certificate.c
 * @brief Tests for the self-signed DTLS certificate.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include <mbedtls/x509_crt.h>

#include "security/crypto/certificate.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/digest.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

static void test_creates_a_parsable_self_signed_certificate(void)
{
    nethernet_certificate *certificate = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_certificate_create_self_signed(&allocator, &certificate));

    size_t size = 0;
    const uint8_t *der = nethernet_certificate_der(certificate, &size);
    TEST_ASSERT_NOT_NULL(der);
    TEST_ASSERT_GREATER_THAN_size_t(100, size);

    mbedtls_x509_crt parsed;
    mbedtls_x509_crt_init(&parsed);
    TEST_ASSERT_EQUAL_INT(0, mbedtls_x509_crt_parse_der(&parsed, der, size));

    uint32_t flags = 0;
    TEST_ASSERT_EQUAL_INT(0, mbedtls_x509_crt_verify(&parsed, &parsed, NULL, NULL, &flags, NULL, NULL));
    mbedtls_x509_crt_free(&parsed);

    uint8_t expected[NETHERNET_SHA256_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_digest_sha256(der, size, expected));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, nethernet_certificate_fingerprint(certificate), NETHERNET_SHA256_SIZE);

    nethernet_certificate_destroy(certificate);
}

static void test_each_certificate_has_its_own_key(void)
{
    nethernet_certificate *first = NULL;
    nethernet_certificate *second = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_certificate_create_self_signed(&allocator, &first));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_certificate_create_self_signed(&allocator, &second));
    TEST_ASSERT_NOT_EQUAL_INT(0,
                              memcmp(nethernet_certificate_fingerprint(first),
                                     nethernet_certificate_fingerprint(second), NETHERNET_SHA256_SIZE));
    nethernet_certificate_destroy(first);
    nethernet_certificate_destroy(second);
}

static void test_reports_out_of_memory(void)
{
    counter.allowed = 0;
    nethernet_certificate *certificate = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY,
                          nethernet_certificate_create_self_signed(&allocator, &certificate));
    TEST_ASSERT_NULL(certificate);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_creates_a_parsable_self_signed_certificate);
    RUN_TEST(test_each_certificate_has_its_own_key);
    RUN_TEST(test_reports_out_of_memory);

    return UNITY_END();
}
