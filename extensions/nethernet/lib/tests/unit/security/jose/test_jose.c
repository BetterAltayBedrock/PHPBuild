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
 * @file test_jose.c
 * @brief Tests for signing keys, verification keys, JWK, JWK sets and JWS.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "core/encoding/base64.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/jose/jwk.h"
#include "security/jose/jwk_set.h"
#include "security/jose/jws.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_signing_key signing;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_generate(&signing));
}

void tearDown(void)
{
    nethernet_signing_key_destroy(&signing);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void import_public(const nethernet_signing_key *key, nethernet_verification_key *out)
{
    char text[512];
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, text, sizeof(text));
    nethernet_jwk_write_public(&writer, key);
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_writer_finish(&writer, &size));
    nethernet_json_token tokens[16];
    nethernet_json_document document;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_parse(text, size, tokens, 16, &document));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jwk_import(&document, 0, out));
}

static void test_signing_key_export_and_import_keep_the_identity(void)
{
    uint8_t scalar[NETHERNET_SIGNING_KEY_PRIVATE_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_export(&signing, scalar));
    nethernet_signing_key copy;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_import(&copy, scalar));
    TEST_ASSERT_EQUAL_MEMORY(signing.x, copy.x, sizeof(copy.x));
    TEST_ASSERT_EQUAL_MEMORY(signing.y, copy.y, sizeof(copy.y));

    uint8_t signature[NETHERNET_SIGNING_KEY_SIGNATURE_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_sign(&copy, "data", 4, signature));
    nethernet_verification_key key;
    import_public(&signing, &key);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNATURE_ES384, key.algorithm);
    TEST_ASSERT_TRUE(nethernet_verification_key_verify(&key, "data", 4, signature, sizeof(signature)));
    TEST_ASSERT_FALSE(nethernet_verification_key_verify(&key, "date", 4, signature, sizeof(signature)));
    nethernet_verification_key_destroy(&key);
    nethernet_signing_key_destroy(&copy);

    memset(scalar, 0xff, sizeof(scalar));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CRYPTO_FAILURE, nethernet_signing_key_import(&copy, scalar));
    TEST_ASSERT_FALSE(copy.loaded);
}

static void test_compact_and_detached_signatures(void)
{
    char compact[512];
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_OK,
        nethernet_jws_sign(&allocator, &signing, "{\"alg\":\"ES384\",\"kid\":\"a1\"}", "{\"x\":1}", 7, false,
                           (nethernet_text_output){.buffer = compact, .capacity = sizeof(compact), .size = &size}));
    nethernet_jws_parts parts;
    nethernet_jws_header header;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jws_split(compact, size, &parts));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jws_read_header(&parts, &header));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNATURE_ES384, header.algorithm);
    TEST_ASSERT_EQUAL_STRING("a1", header.key_id);
    char payload[32];
    size_t payload_size = 0;
    TEST_ASSERT_TRUE(nethernet_jws_decode_payload(&parts, payload, sizeof(payload), &payload_size));
    TEST_ASSERT_EQUAL_STRING("{\"x\":1}", payload);

    nethernet_verification_key key;
    import_public(&signing, &key);
    TEST_ASSERT_TRUE(nethernet_jws_verify(&allocator, &parts, parts.payload, parts.payload_size, &key));
    TEST_ASSERT_FALSE(nethernet_jws_verify(&allocator, &parts, "e30", 3, &key));

    char detached[512];
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_OK,
        nethernet_jws_sign(&allocator, &signing, "{\"alg\":\"ES384\"}", "{\"x\":1}", 7, true,
                           (nethernet_text_output){.buffer = detached, .capacity = sizeof(detached), .size = &size}));
    TEST_ASSERT_NOT_NULL(strstr(detached, ".."));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jws_split(detached, size, &parts));
    TEST_ASSERT_EQUAL_size_t(0, parts.payload_size);
    char encoded[16];
    const size_t encoded_size = nethernet_base64_encode("{\"x\":1}", 7, NETHERNET_BASE64_URL, encoded, sizeof(encoded));
    TEST_ASSERT_TRUE(nethernet_jws_verify(&allocator, &parts, encoded, encoded_size, &key));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL,
                          nethernet_jws_sign(&allocator, &signing, "{\"alg\":\"ES384\"}", "x", 1, true,
                                             (nethernet_text_output){.buffer = detached, .capacity = 10,
                                                                     .size = &size}));
    nethernet_verification_key_destroy(&key);
}

static void test_rejects_bad_tokens(void)
{
    nethernet_jws_parts parts;
    nethernet_jws_header header;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_jws_split("a.b", 3, &parts));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_jws_split("a.b.c.d", 7, &parts));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_jws_split(".b.c", 4, &parts));
    const char *none = "eyJhbGciOiJub25lIn0.e30.c2ln";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jws_split(none, strlen(none), &parts));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_jws_read_header(&parts, &header));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jws_split("e30.e30.c2ln", 12, &parts));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_jws_read_header(&parts, &header));
}

static size_t der_integer(const uint8_t *der, size_t *offset, const uint8_t **out)
{
    TEST_ASSERT_EQUAL_HEX8(0x02, der[(*offset)++]);
    size_t length = der[(*offset)++];

    if (length & 0x80u) {
        size_t bytes = length & 0x7fu;
        length = 0;

        while (bytes-- > 0) {
            length = length << 8 | der[(*offset)++];
        }
    }

    *out = der + *offset;
    *offset += length;

    return length;
}

static void test_rsa_and_p256_keys_from_a_key_set(void)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_RSA_KEY_PAIR);
    psa_set_key_bits(&attributes, 2048);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_RSA_PKCS1V15_SIGN(PSA_ALG_SHA_256));
    mbedtls_svc_key_id_t rsa;
    TEST_ASSERT_EQUAL_INT(PSA_SUCCESS, psa_generate_key(&attributes, &rsa));
    uint8_t der[600];
    size_t der_size = 0;
    TEST_ASSERT_EQUAL_INT(PSA_SUCCESS, psa_export_public_key(rsa, der, sizeof(der), &der_size));
    size_t offset = der[1] == 0x82 ? 4 : 3;
    const uint8_t *modulus = NULL;
    const uint8_t *exponent = NULL;
    const size_t modulus_size = der_integer(der, &offset, &modulus);
    const size_t exponent_size = der_integer(der, &offset, &exponent);

    static char n[600];
    static char e[16];
    n[nethernet_base64_encode(modulus, modulus_size, NETHERNET_BASE64_URL, n, sizeof(n) - 1)] = '\0';
    e[nethernet_base64_encode(exponent, exponent_size, NETHERNET_BASE64_URL, e, sizeof(e) - 1)] = '\0';

    mbedtls_svc_key_id_t p256;
    psa_key_attributes_t ec = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&ec, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&ec, 256);
    psa_set_key_usage_flags(&ec, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&ec, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    TEST_ASSERT_EQUAL_INT(PSA_SUCCESS, psa_generate_key(&ec, &p256));
    uint8_t point[65];
    size_t point_size = 0;
    TEST_ASSERT_EQUAL_INT(PSA_SUCCESS, psa_export_public_key(p256, point, sizeof(point), &point_size));
    char x[64];
    char y[64];
    x[nethernet_base64_encode(point + 1, 32, NETHERNET_BASE64_URL, x, sizeof(x) - 1)] = '\0';
    y[nethernet_base64_encode(point + 33, 32, NETHERNET_BASE64_URL, y, sizeof(y) - 1)] = '\0';

    static char set_text[2048];
    snprintf(
        set_text, sizeof(set_text),
        "{\"keys\":[{\"kty\":\"oct\",\"k\":\"AA\"},{\"kid\":\"rsa1\",\"kty\":\"RSA\",\"alg\":\"RS256\",\"n\":\"%s\","
        "\"e\":\"%s\"},{\"kid\":\"ec1\",\"kty\":\"EC\",\"crv\":\"P-256\",\"x\":\"%s\",\"y\":\"%s\"}]}",
        n, e, x, y);
    static nethernet_jwk_set set;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jwk_set_load(&set, set_text, strlen(set_text)));
    TEST_ASSERT_EQUAL_size_t(2, set.count);

    const uint8_t *input = (const uint8_t *)"header.payload";
    uint8_t signature[256];
    size_t signature_size = 0;
    TEST_ASSERT_EQUAL_INT(PSA_SUCCESS, psa_sign_message(rsa, PSA_ALG_RSA_PKCS1V15_SIGN(PSA_ALG_SHA_256), input, 14,
                                                        signature, sizeof(signature), &signature_size));
    nethernet_jws_header header = {.algorithm = NETHERNET_SIGNATURE_RS256, .key_id = "rsa1"};
    const nethernet_verification_key *found = nethernet_jwk_set_find(&set, &header);
    TEST_ASSERT_NOT_NULL(found);
    TEST_ASSERT_TRUE(nethernet_verification_key_verify(found, input, 14, signature, signature_size));

    TEST_ASSERT_EQUAL_INT(PSA_SUCCESS, psa_sign_message(p256, PSA_ALG_ECDSA(PSA_ALG_SHA_256), input, 14, signature,
                                                        sizeof(signature), &signature_size));
    header = (nethernet_jws_header){.algorithm = NETHERNET_SIGNATURE_ES256, .key_id = "ec1"};
    found = nethernet_jwk_set_find(&set, &header);
    TEST_ASSERT_NOT_NULL(found);
    TEST_ASSERT_TRUE(nethernet_verification_key_verify(found, input, 14, signature, signature_size));
    header = (nethernet_jws_header){.algorithm = NETHERNET_SIGNATURE_ES384, .key_id = "ec1"};
    TEST_ASSERT_NULL(nethernet_jwk_set_find(&set, &header));

    nethernet_jwk_set_clear(&set);
    psa_destroy_key(rsa);
    psa_destroy_key(p256);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_jwk_set_load(&set, "{\"keys\":[]}", 11));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_signing_key_export_and_import_keep_the_identity);
    RUN_TEST(test_compact_and_detached_signatures);
    RUN_TEST(test_rejects_bad_tokens);
    RUN_TEST(test_rsa_and_p256_keys_from_a_key_set);

    return UNITY_END();
}
