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
 * @file test_identity.c
 * @brief Tests for host and player identities of endpoint signaling.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "core/encoding/base64.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/public_key_info.h"
#include "security/identity/identity_assertion.h"
#include "security/jose/jwk.h"
#include "security/jose/jws.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_signing_key host;
static uint8_t fingerprint[NETHERNET_SHA256_SIZE];
static char identity[NETHERNET_IDENTITY_TEXT_LIMIT];

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_generate(&host));

    for (size_t index = 0; index < sizeof(fingerprint); ++index) {
        fingerprint[index] = (uint8_t)((index * 13) + 1);
    }
}

void tearDown(void)
{
    nethernet_signing_key_destroy(&host);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static size_t write_der_key(const nethernet_signing_key *key, char *out, const size_t capacity)
{
    nethernet_ec_public_point point;
    uint8_t der[NETHERNET_PUBLIC_KEY_INFO_LIMIT];
    nethernet_signing_key_public_point(key, &point);
    const size_t der_size = nethernet_public_key_info_write(&point, der, sizeof(der));
    TEST_ASSERT_EQUAL_size_t(120, der_size);

    const size_t size = nethernet_base64_encode(der, der_size, NETHERNET_BASE64_STANDARD, out, capacity);
    out[size] = '\0';

    return size;
}

static void test_public_key_info_round_trip(void)
{
    nethernet_ec_public_point point;
    nethernet_ec_public_point read;
    uint8_t der[NETHERNET_PUBLIC_KEY_INFO_LIMIT];
    nethernet_signing_key_public_point(&host, &point);
    const size_t size = nethernet_public_key_info_write(&point, der, sizeof(der));
    TEST_ASSERT_EQUAL_size_t(120, size);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_public_key_info_write(&point, der, size - 1));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_public_key_info_read(der, size, &read));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNATURE_ES384, read.algorithm);
    TEST_ASSERT_EQUAL_MEMORY(point.x, read.x, 48);
    TEST_ASSERT_EQUAL_MEMORY(point.y, read.y, 48);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_public_key_info_read(der, size - 1, &read));
    der[3] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_public_key_info_read(der, size, &read));

    /* Public key of the P-256 example in RFC 7515 appendix A.3, in DER form. */
    static const char p256[] =
        "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEf83OJ3D2xF1Bg8vub9tLe1gHMzV76e8Tus9uPHvRVEXH8UTNG72bfo"
        "cs3+257rn0s2ldbqkLJK2KRiMohYjlrQ==";
    size_t der_size = 0;
    TEST_ASSERT_TRUE(nethernet_base64_decode(p256, strlen(p256), NETHERNET_BASE64_STANDARD, der, sizeof(der),
                                             &der_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_public_key_info_read(der, der_size, &read));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNATURE_ES256, read.algorithm);
    TEST_ASSERT_EQUAL_HEX8(0x7f, read.x[0]);
    TEST_ASSERT_EQUAL_HEX8(0xad, read.y[31]);
}

static void test_host_identity_round_trip(void)
{
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_BUFFER_TOO_SMALL,
        nethernet_identity_create_host(&allocator, &host, fingerprint, "self", 1000, 3600,
                                       (nethernet_text_output){.buffer = NULL, .capacity = 0, .size = &size}));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_host(&allocator, &host, fingerprint, "self", 1000, 3600,
                                                         (nethernet_text_output){.buffer = identity,
                                                                                 .capacity = sizeof(identity),
                                                                                 .size = &size}));
    TEST_ASSERT_EQUAL_size_t(strlen(identity), size);

    uint8_t first[NETHERNET_SHA256_SIZE];
    uint8_t second[NETHERNET_SHA256_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_verify_host(&allocator, identity, size, fingerprint, first));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_host(&allocator, &host, fingerprint, "other", 5000, 60,
                                                         (nethernet_text_output){.buffer = identity,
                                                                                 .capacity = sizeof(identity),
                                                                                 .size = &size}));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_verify_host(&allocator, identity, size, fingerprint, second));
    TEST_ASSERT_EQUAL_MEMORY(first, second, sizeof(first));

    uint8_t other[NETHERNET_SHA256_SIZE];
    memcpy(other, fingerprint, sizeof(other));
    other[0] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED,
                          nethernet_identity_verify_host(&allocator, identity, size, other, second));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_identity_verify_host(&allocator, "bm90IGpzb24=", 12, fingerprint, second));
}

static size_t sign_token(const nethernet_signing_key *signer, const char *header, const char *claims, char *out,
                         const size_t capacity)
{
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_jws_sign(&allocator, signer, header, claims, strlen(claims), false,
                                             (nethernet_text_output){.buffer = out, .capacity = capacity,
                                                                     .size = &size}));

    return size;
}

static void test_host_with_der_key_is_accepted(void)
{
    static char der[256];
    static char claims[512];
    static char token[2048];
    write_der_key(&host, der, sizeof(der));
    snprintf(claims, sizeof(claims), "{\"cpk\":\"%s\",\"exp\":1,\"iat\":0}", der);
    sign_token(&host, "{\"alg\":\"ES384\"}", claims, token, sizeof(token));

    size_t size = 0;
    uint8_t thumbprint[NETHERNET_SHA256_SIZE];
    uint8_t expected[NETHERNET_SHA256_SIZE];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_player(&allocator, token, &host, fingerprint, "self",
                                                           (nethernet_text_output){.buffer = identity,
                                                                                   .capacity = sizeof(identity),
                                                                                   .size = &size}));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_verify_host(&allocator, identity, size, fingerprint, thumbprint));

    nethernet_ec_public_point point;
    nethernet_signing_key_public_point(&host, &point);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jwk_ec_thumbprint(&point, expected));
    TEST_ASSERT_EQUAL_MEMORY(expected, thumbprint, sizeof(expected));
}

typedef struct service_fixture {
    nethernet_signing_key service;
    nethernet_signing_key player;
    nethernet_jwk_set set;
    char token[4096];
    char claims[2048];
    char verified[2048];
} service_fixture;

static void service_fixture_init(service_fixture *fixture, const int64_t expires)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_generate(&fixture->service));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_signing_key_generate(&fixture->player));

    char der[256];
    write_der_key(&fixture->player, der, sizeof(der));
    snprintf(fixture->claims, sizeof(fixture->claims),
             "{\"aud\":[\"other\",\"" NETHERNET_IDENTITY_MULTIPLAYER_AUDIENCE "\"],\"cpk\":\"%s\",\"exp\":%lld,"
             "\"iss\":\"https://auth.example/\",\"nbf\":50,\"xid\":\"2535400000000000\"}",
             der, (long long)expires);
    sign_token(&fixture->service, "{\"alg\":\"ES384\",\"kid\":\"svc\"}", fixture->claims, fixture->token,
               sizeof(fixture->token));

    char set_text[1024];
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, set_text, sizeof(set_text));
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, "keys");
    nethernet_json_writer_begin_array(&writer);
    nethernet_ec_public_point point;
    nethernet_signing_key_public_point(&fixture->service, &point);
    nethernet_jwk_write_point(&writer, &point);
    nethernet_json_writer_end_array(&writer);
    nethernet_json_writer_end_object(&writer);
    size_t set_size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_json_writer_finish(&writer, &set_size));

    /* The key gets the identifier the token names. */
    char named[1100];
    snprintf(named, sizeof(named), "{\"keys\":[{\"kid\":\"svc\",%s", set_text + strlen("{\"keys\":[{"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_jwk_set_load(&fixture->set, named, strlen(named)));
}

static void service_fixture_destroy(service_fixture *fixture)
{
    nethernet_jwk_set_clear(&fixture->set);
    nethernet_signing_key_destroy(&fixture->service);
    nethernet_signing_key_destroy(&fixture->player);
}

static nethernet_status verify_player(service_fixture *fixture, const nethernet_player_check *check, const size_t size,
                                      nethernet_player_identity_kind *kind, const size_t capacity)
{
    size_t verified_size = 0;

    return nethernet_identity_verify_player(
        &allocator, identity, size, fingerprint, check, kind,
        (nethernet_text_output){.buffer = fixture->verified, .capacity = capacity, .size = &verified_size});
}

static void test_player_identity_is_checked_against_service_keys(void)
{
    static service_fixture fixture;
    service_fixture_init(&fixture, 9000);

    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_player(&allocator, fixture.token, &fixture.player, fingerprint,
                                                           "https://auth.example/",
                                                           (nethernet_text_output){.buffer = identity,
                                                                                   .capacity = sizeof(identity),
                                                                                   .size = &size}));
    nethernet_player_check check = {
        .service_keys = &fixture.set,
        .issuer = "https://auth.example",
        .audience = NETHERNET_IDENTITY_MULTIPLAYER_AUDIENCE,
        .now_seconds = 100,
        .leeway_seconds = 60,
    };
    nethernet_player_identity_kind kind = NETHERNET_PLAYER_IDENTITY_SELF_SIGNED;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));
    TEST_ASSERT_EQUAL_INT(NETHERNET_PLAYER_IDENTITY_SERVICE, kind);
    TEST_ASSERT_NOT_NULL(strstr(fixture.verified, "\"xid\":\"2535400000000000\""));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL, verify_player(&fixture, &check, size, &kind, 10));

    check.now_seconds = 9059;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));
    check.now_seconds = 9060;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));
    check.now_seconds = -11;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));

    check.now_seconds = 100;
    check.issuer = "https://other.example/";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));
    check.issuer = NULL;
    check.audience = "api://elsewhere";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));
    check.audience = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));

    check.service_keys = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK, verify_player(&fixture, &check, size, &kind, 2048));
    check.service_keys = &fixture.set;
    sign_token(&fixture.service, "{\"alg\":\"ES384\",\"kid\":\"rotated\"}", fixture.claims, fixture.token,
               sizeof(fixture.token));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_player(&allocator, fixture.token, &fixture.player, fingerprint,
                                                           "https://auth.example/",
                                                           (nethernet_text_output){.buffer = identity,
                                                                                   .capacity = sizeof(identity),
                                                                                   .size = &size}));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK, verify_player(&fixture, &check, size, &kind, 2048));

    /* The fingerprint must be signed by the key the token names. */
    sign_token(&fixture.service, "{\"alg\":\"ES384\",\"kid\":\"svc\"}", fixture.claims, fixture.token,
               sizeof(fixture.token));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_player(&allocator, fixture.token, &fixture.service, fingerprint,
                                                           "https://auth.example/",
                                                           (nethernet_text_output){.buffer = identity,
                                                                                   .capacity = sizeof(identity),
                                                                                   .size = &size}));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));
    service_fixture_destroy(&fixture);
}

static size_t wrap_player(const char *token, const nethernet_signing_key *key)
{
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_player(&allocator, token, key, fingerprint, "https://auth.example/",
                                                           (nethernet_text_output){.buffer = identity,
                                                                                   .capacity = sizeof(identity),
                                                                                   .size = &size}));

    return size;
}

/* A token signed by the player itself is judged by the service key it names, and by its own key when it names none:
 * the set also matches tokens without an identifier. */
static void test_a_self_signed_token_cannot_name_a_service_key(void)
{
    static service_fixture fixture;
    service_fixture_init(&fixture, 9000);
    const nethernet_player_check check = {.service_keys = &fixture.set, .now_seconds = 100, .leeway_seconds = 60};
    nethernet_player_identity_kind kind = NETHERNET_PLAYER_IDENTITY_SERVICE;

    sign_token(&fixture.player, "{\"alg\":\"ES384\",\"kid\":\"svc\"}", fixture.claims, fixture.token,
               sizeof(fixture.token));
    size_t size = wrap_player(fixture.token, &fixture.player);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));

    sign_token(&fixture.player, "{\"alg\":\"ES384\"}", fixture.claims, fixture.token, sizeof(fixture.token));
    size = wrap_player(fixture.token, &fixture.player);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));
    TEST_ASSERT_EQUAL_INT(NETHERNET_PLAYER_IDENTITY_SELF_SIGNED, kind);

    sign_token(&fixture.service, "{\"alg\":\"ES384\"}", fixture.claims, fixture.token, sizeof(fixture.token));
    size = wrap_player(fixture.token, &fixture.player);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));
    TEST_ASSERT_EQUAL_INT(NETHERNET_PLAYER_IDENTITY_SERVICE, kind);
    service_fixture_destroy(&fixture);
}

static void test_only_service_tokens_pass_when_asked(void)
{
    static service_fixture fixture;
    service_fixture_init(&fixture, 9000);
    nethernet_player_check check = {
        .service_keys = &fixture.set,
        .now_seconds = 100,
        .leeway_seconds = 60,
        .service_only = true,
    };
    nethernet_player_identity_kind kind = NETHERNET_PLAYER_IDENTITY_SELF_SIGNED;
    size_t size = wrap_player(fixture.token, &fixture.player);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));
    TEST_ASSERT_EQUAL_INT(NETHERNET_PLAYER_IDENTITY_SERVICE, kind);

    sign_token(&fixture.player, "{\"alg\":\"ES384\"}", fixture.claims, fixture.token, sizeof(fixture.token));
    size = wrap_player(fixture.token, &fixture.player);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));

    /* A service without keys of this algorithm will not get one for a token that names none. */
    nethernet_jwk_set empty = {.count = 0};
    check.service_keys = &empty;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));
    check.service_keys = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK, verify_player(&fixture, &check, size, &kind, 2048));

    sign_token(&fixture.player, "{\"alg\":\"ES384\",\"kid\":\"unknown\"}", fixture.claims, fixture.token,
               sizeof(fixture.token));
    size = wrap_player(fixture.token, &fixture.player);
    check.service_keys = &fixture.set;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK, verify_player(&fixture, &check, size, &kind, 2048));
    service_fixture_destroy(&fixture);
}

static void test_validity_times_may_be_any_integer(void)
{
    static service_fixture fixture;
    service_fixture_init(&fixture, INT64_MAX);
    const nethernet_player_check check = {.service_keys = &fixture.set, .now_seconds = 100, .leeway_seconds = 60};
    nethernet_player_identity_kind kind = NETHERNET_PLAYER_IDENTITY_SELF_SIGNED;
    const size_t size = wrap_player(fixture.token, &fixture.player);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));
    service_fixture_destroy(&fixture);
}

static void test_offline_player_identity_is_self_signed(void)
{
    static service_fixture fixture;
    service_fixture_init(&fixture, 9000);

    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_identity_create_offline_player(&allocator, &fixture.player, fingerprint, 1000,
                                                                   (nethernet_text_output){.buffer = identity,
                                                                                           .capacity = sizeof(identity),
                                                                                           .size = &size}));
    const nethernet_player_check check = {
        .service_keys = NULL,
        .issuer = "https://auth.example",
        .audience = NETHERNET_IDENTITY_MULTIPLAYER_AUDIENCE,
        .now_seconds = 99999,
        .leeway_seconds = 0,
    };
    nethernet_player_identity_kind kind = NETHERNET_PLAYER_IDENTITY_SERVICE;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, verify_player(&fixture, &check, size, &kind, 2048));
    TEST_ASSERT_EQUAL_INT(NETHERNET_PLAYER_IDENTITY_SELF_SIGNED, kind);
    TEST_ASSERT_NOT_NULL(strstr(fixture.verified, "\"exp\":1060"));

    static char decoded[NETHERNET_IDENTITY_TEXT_LIMIT];
    size_t decoded_size = 0;
    TEST_ASSERT_TRUE(nethernet_base64_decode(identity, size, NETHERNET_BASE64_STANDARD, (uint8_t *)decoded,
                                             sizeof(decoded), &decoded_size));
    decoded[decoded_size] = '\0';
    TEST_ASSERT_NOT_NULL(strstr(decoded, NETHERNET_IDENTITY_OFFLINE_DOMAIN));

    fingerprint[5] ^= 1;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, verify_player(&fixture, &check, size, &kind, 2048));
    service_fixture_destroy(&fixture);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_public_key_info_round_trip);
    RUN_TEST(test_host_identity_round_trip);
    RUN_TEST(test_host_with_der_key_is_accepted);
    RUN_TEST(test_player_identity_is_checked_against_service_keys);
    RUN_TEST(test_a_self_signed_token_cannot_name_a_service_key);
    RUN_TEST(test_only_service_tokens_pass_when_asked);
    RUN_TEST(test_validity_times_may_be_any_integer);
    RUN_TEST(test_offline_player_identity_is_self_signed);

    return UNITY_END();
}
