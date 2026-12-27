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
 * @file test_crypto_primitives.c
 * @brief Tests for library start-up, random bytes, digests, HMAC keys and constant-time comparison.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/concurrency/thread/thread.h"
#include "core/memory/default_allocator.h"
#include "security/crypto/constant_time.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/digest.h"
#include "security/crypto/hmac_key.h"
#include "security/crypto/random.h"
#include "unity.h"

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void acquire_entry(void *argument)
{
    *(nethernet_status *)argument = nethernet_crypto_library_acquire();
}

static void test_acquire_is_idempotent_and_thread_safe(void)
{
    enum { thread_count = 8 };
    nethernet_thread *threads[thread_count];
    nethernet_status results[thread_count];

    for (int index = 0; index < thread_count; index++) {
        results[index] = NETHERNET_STATUS_SYSTEM_FAILURE;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_thread_start(nethernet_default_allocator(), "crypto", acquire_entry,
                                                     &results[index], &threads[index]));
    }

    for (int index = 0; index < thread_count; index++) {
        nethernet_thread_join(threads[index]);
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, results[index]);
    }
}

static void test_random_bytes_vary(void)
{
    uint8_t first[32];
    uint8_t second[32];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_random_fill(first, sizeof(first)));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_random_fill(second, sizeof(second)));
    TEST_ASSERT_NOT_EQUAL_INT(0, memcmp(first, second, sizeof(first)));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_random_fill(NULL, 0));

    uint64_t a = 0;
    uint64_t b = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_random_u64(&a));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_random_u64(&b));
    TEST_ASSERT_NOT_EQUAL_UINT64(a, b);
}

static void test_sha1_and_sha256_known_answers(void)
{
    const uint8_t sha1_abc[NETHERNET_SHA1_SIZE] = {
        0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e,
        0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d,
    };
    const uint8_t sha256_abc[NETHERNET_SHA256_SIZE] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad,
    };
    uint8_t digest[NETHERNET_SHA256_SIZE];

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_digest_sha1("abc", 3, digest));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(sha1_abc, digest, NETHERNET_SHA1_SIZE);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_digest_sha256("abc", 3, digest));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(sha256_abc, digest, NETHERNET_SHA256_SIZE);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_digest_sha256(NULL, 3, digest));

    /* RFC 1321 test suite. */
    const uint8_t md5_abc[NETHERNET_MD5_SIZE] = {
        0x90, 0x01, 0x50, 0x98, 0x3c, 0xd2, 0x4f, 0xb0, 0xd6, 0x96, 0x3f, 0x7d, 0x28, 0xe1, 0x7f, 0x72,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_digest_md5("abc", 3, digest));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(md5_abc, digest, NETHERNET_MD5_SIZE);
}

static void test_hmac_sha1_rfc2202_case_one(void)
{
    uint8_t secret[20];
    memset(secret, 0x0b, sizeof(secret));
    const uint8_t expected[NETHERNET_SHA1_SIZE] = {
        0xb6, 0x17, 0x31, 0x86, 0x55, 0x05, 0x72, 0x64, 0xe2, 0x8b,
        0xc0, 0xb6, 0xfb, 0x37, 0x8c, 0x8e, 0xf1, 0x46, 0xbe, 0x00,
    };

    nethernet_hmac_key key;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_hmac_key_import_sha1(&key, secret, sizeof(secret)));
    uint8_t mac[NETHERNET_SHA1_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_hmac_key_compute(&key, "Hi There", 8, mac));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, mac, NETHERNET_SHA1_SIZE);
    TEST_ASSERT_TRUE(nethernet_hmac_key_verify(&key, "Hi There", 8, expected));
    mac[0] ^= 1;
    TEST_ASSERT_FALSE(nethernet_hmac_key_verify(&key, "Hi There", 8, mac));
    nethernet_hmac_key_destroy(&key);
    nethernet_hmac_key_destroy(&key);
}

static void test_constant_time_equal(void)
{
    TEST_ASSERT_TRUE(nethernet_constant_time_equal("abcd", "abcd", 4));
    TEST_ASSERT_FALSE(nethernet_constant_time_equal("abcd", "abce", 4));
    TEST_ASSERT_TRUE(nethernet_constant_time_equal("x", "y", 0));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_acquire_is_idempotent_and_thread_safe);
    RUN_TEST(test_random_bytes_vary);
    RUN_TEST(test_sha1_and_sha256_known_answers);
    RUN_TEST(test_hmac_sha1_rfc2202_case_one);
    RUN_TEST(test_constant_time_equal);

    return UNITY_END();
}
