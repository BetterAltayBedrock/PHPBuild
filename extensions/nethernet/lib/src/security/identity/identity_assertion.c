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
 * @file identity_assertion.c
 * @brief The a=identity attribute of NetherNet endpoint signaling.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/identity/identity_assertion.h"

#include <string.h>

#include "core/encoding/base64.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/text_builder.h"
#include "core/json/json_writer.h"
#include "core/memory/allocation.h"
#include "security/crypto/public_key_info.h"
#include "security/jose/jose_names.h"
#include "security/jose/jwk.h"
#include "security/jose/jws.h"

/* Protected header of the tokens this module signs. */
#define IDENTITY_JWS_HEADER        "{\"" NETHERNET_JOSE_KEY_ALG "\":\"" NETHERNET_JOSE_VALUE_ES384 "\"}"
#define ASSERTION_KEY_FINGERPRINT  "fingerprint"
#define ASSERTION_KEY_ALGORITHM    "algorithm"
#define ASSERTION_VALUE_SHA_256    "sha-256"
#define ASSERTION_KEY_DIGEST       "digest"
#define ASSERTION_KEY_FINGERPRINTS "fingerprints"
#define ASSERTION_KEY_TOKEN        "token"
#define ASSERTION_KEY_ASSERTION    "assertion"
#define ASSERTION_KEY_IDP          "idp"
#define ASSERTION_KEY_DOMAIN       "domain"
#define ASSERTION_KEY_PROTOCOL     "protocol"
#define ASSERTION_VALUE_DEFAULT    "default"
#define ASSERTION_KEY_CPK          "cpk"
#define ASSERTION_KEY_EXP          "exp"
#define ASSERTION_KEY_IAT          "iat"
#define ASSERTION_KEY_NBF          "nbf"
#define ASSERTION_KEY_ISS          "iss"
#define ASSERTION_KEY_AUD          "aud"

enum { fingerprint_text_size = (NETHERNET_SHA256_SIZE * 3) - 1, small_text = 1024, token_limit = 512 };

typedef struct identity_workspace {
    char identity[NETHERNET_IDENTITY_TEXT_LIMIT];
    char assertion[NETHERNET_IDENTITY_TEXT_LIMIT];
    char token[NETHERNET_IDENTITY_TEXT_LIMIT];
    char claims[NETHERNET_IDENTITY_TEXT_LIMIT];
    char fingerprints[small_text];
    char canonical[small_text];
    nethernet_json_token outer_tokens[token_limit];
    nethernet_json_token assertion_tokens[token_limit];
    nethernet_json_token claim_tokens[token_limit];
    nethernet_json_document outer;
    nethernet_json_document assertion_document;
    nethernet_json_document claim_document;
    size_t token_size;
    size_t claims_size;
    size_t fingerprints_size;
} identity_workspace;

static identity_workspace *identity_workspace_acquire(const nethernet_allocator *allocator)
{
    return nethernet_allocate(allocator, sizeof(identity_workspace), _Alignof(identity_workspace));
}

static void identity_workspace_release(const nethernet_allocator *allocator, identity_workspace *workspace)
{
    nethernet_release(allocator, workspace, sizeof(*workspace));
}

/* Builds {"fingerprint":[{"algorithm":"sha-256","digest":"AA:BB:..."}]} with sorted keys and no spaces. */
static size_t identity_canonical_fingerprint(const uint8_t fingerprint[NETHERNET_SHA256_SIZE], char *buffer,
                                             const size_t capacity)
{
    char digest[fingerprint_text_size + 1];
    nethernet_text_builder text;
    nethernet_text_builder_init(&text, digest, sizeof(digest));
    nethernet_text_builder_append_hex(&text, fingerprint, NETHERNET_SHA256_SIZE, ':');
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, buffer, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_FINGERPRINT);
    nethernet_json_writer_begin_array(&writer);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_ALGORITHM);
    nethernet_json_writer_string(&writer, ASSERTION_VALUE_SHA_256);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_DIGEST);
    nethernet_json_writer_string_bytes(&writer, digest, fingerprint_text_size);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_end_array(&writer);
    nethernet_json_writer_end_object(&writer);
    size_t size = 0;

    return nethernet_json_writer_finish(&writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

static nethernet_status identity_wrap(const nethernet_allocator *allocator, identity_workspace *workspace,
                                      const nethernet_signing_key *key,
                                      const uint8_t fingerprint[NETHERNET_SHA256_SIZE], const char *domain,
                                      const nethernet_text_output output)
{
    char *buffer = output.buffer;
    const size_t capacity = output.capacity;
    size_t *out_size = output.size;

    const size_t canonical_size = identity_canonical_fingerprint(fingerprint, workspace->canonical, small_text);
    const nethernet_status status =
        nethernet_jws_sign(allocator, key, IDENTITY_JWS_HEADER, workspace->canonical, canonical_size, true,
                           (nethernet_text_output){
                               .buffer = workspace->fingerprints,
                               .capacity = small_text,
                               .size = &workspace->fingerprints_size,
                           });

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, workspace->assertion, sizeof(workspace->assertion));
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_FINGERPRINTS);
    nethernet_json_writer_string_bytes(&writer, workspace->fingerprints, workspace->fingerprints_size);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_TOKEN);
    nethernet_json_writer_string_bytes(&writer, workspace->token, workspace->token_size);
    nethernet_json_writer_end_object(&writer);
    size_t assertion_size = 0;

    if (nethernet_json_writer_finish(&writer, &assertion_size) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_json_writer_init(&writer, workspace->identity, sizeof(workspace->identity));
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_ASSERTION);
    nethernet_json_writer_string_bytes(&writer, workspace->assertion, assertion_size);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_IDP);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_DOMAIN);
    nethernet_json_writer_string(&writer, domain);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_PROTOCOL);
    nethernet_json_writer_string(&writer, ASSERTION_VALUE_DEFAULT);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_end_object(&writer);
    size_t identity_size = 0;

    if (nethernet_json_writer_finish(&writer, &identity_size) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_size = nethernet_base64_encoded_size(identity_size, NETHERNET_BASE64_STANDARD);

    if (buffer == NULL || capacity <= *out_size) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    nethernet_base64_encode(workspace->identity, identity_size, NETHERNET_BASE64_STANDARD, buffer, capacity);
    buffer[*out_size] = '\0';

    return NETHERNET_STATUS_OK;
}

/* Builds the header of a self-signed token; "x5u" repeats the key in DER form as the game does. */
static size_t identity_self_signed_header(const nethernet_signing_key *key, char *buffer, const size_t capacity)
{
    nethernet_ec_public_point point;
    uint8_t der[NETHERNET_PUBLIC_KEY_INFO_LIMIT];
    char encoded[2 * NETHERNET_PUBLIC_KEY_INFO_LIMIT];
    nethernet_signing_key_public_point(key, &point);
    const size_t der_size = nethernet_public_key_info_write(&point, der, sizeof(der));
    const size_t encoded_size = nethernet_base64_encode(der, der_size, NETHERNET_BASE64_STANDARD, encoded,
                                                        sizeof(encoded));
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, buffer, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, NETHERNET_JOSE_KEY_ALG);
    nethernet_json_writer_string(&writer, NETHERNET_JOSE_VALUE_ES384);
    nethernet_json_writer_key(&writer, NETHERNET_JOSE_KEY_TYP);
    nethernet_json_writer_string(&writer, NETHERNET_JOSE_VALUE_JWT);
    nethernet_json_writer_key(&writer, NETHERNET_JOSE_KEY_X5U);
    nethernet_json_writer_string_bytes(&writer, encoded, encoded_size);
    nethernet_json_writer_end_object(&writer);
    size_t size = 0;

    return nethernet_json_writer_finish(&writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

/* Signs claims {"cpk":<key>,"exp":...,"iat":...} with the key they name; the key is a JWK or base64 DER. */
static nethernet_status identity_self_sign(const nethernet_allocator *allocator, identity_workspace *workspace,
                                           const nethernet_signing_key *key, const bool jwk, const int64_t now_seconds,
                                           const int64_t lifetime_seconds)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, workspace->claims, sizeof(workspace->claims));
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_CPK);

    if (jwk) {
        nethernet_jwk_write_public(&writer, key);
    } else {
        nethernet_ec_public_point point;
        uint8_t der[NETHERNET_PUBLIC_KEY_INFO_LIMIT];
        char encoded[2 * NETHERNET_PUBLIC_KEY_INFO_LIMIT];
        nethernet_signing_key_public_point(key, &point);
        const size_t der_size = nethernet_public_key_info_write(&point, der, sizeof(der));
        const size_t encoded_size = nethernet_base64_encode(der, der_size, NETHERNET_BASE64_STANDARD, encoded,
                                                            sizeof(encoded));
        nethernet_json_writer_string_bytes(&writer, encoded, encoded_size);
    }

    nethernet_json_writer_key(&writer, ASSERTION_KEY_EXP);
    nethernet_json_writer_integer(&writer, now_seconds + lifetime_seconds);
    nethernet_json_writer_key(&writer, ASSERTION_KEY_IAT);
    nethernet_json_writer_integer(&writer, now_seconds);
    nethernet_json_writer_end_object(&writer);
    const nethernet_status status = nethernet_json_writer_finish(&writer, &workspace->claims_size);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    if (identity_self_signed_header(key, workspace->canonical, small_text) == 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    return nethernet_jws_sign(allocator, key, workspace->canonical, workspace->claims, workspace->claims_size, false,
                              (nethernet_text_output){
                                  .buffer = workspace->token,
                                  .capacity = sizeof(workspace->token),
                                  .size = &workspace->token_size,
                              });
}

nethernet_status nethernet_identity_create_host(const nethernet_allocator *allocator, const nethernet_signing_key *key,
                                                const uint8_t fingerprint[NETHERNET_SHA256_SIZE], const char *domain,
                                                const int64_t now_seconds, const int64_t lifetime_seconds,
                                                const nethernet_text_output output)
{
    char *buffer = output.buffer;
    const size_t capacity = output.capacity;
    size_t *out_size = output.size;

    if (key == NULL || !key->loaded || fingerprint == NULL || domain == NULL || out_size == NULL ||
        lifetime_seconds <= 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    identity_workspace *workspace = identity_workspace_acquire(allocator);

    if (workspace == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_status status = identity_self_sign(allocator, workspace, key, true, now_seconds, lifetime_seconds);

    if (status == NETHERNET_STATUS_OK) {
        status = identity_wrap(allocator, workspace, key, fingerprint, domain,
                               (nethernet_text_output){.buffer = buffer, .capacity = capacity, .size = out_size});
    }

    identity_workspace_release(allocator, workspace);

    return status;
}

nethernet_status nethernet_identity_create_offline_player(const nethernet_allocator *allocator,
                                                          const nethernet_signing_key *key,
                                                          const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                                          const int64_t now_seconds, const nethernet_text_output output)
{
    char *buffer = output.buffer;
    const size_t capacity = output.capacity;
    size_t *out_size = output.size;

    if (key == NULL || !key->loaded || fingerprint == NULL || out_size == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    identity_workspace *workspace = identity_workspace_acquire(allocator);

    if (workspace == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_status status = identity_self_sign(allocator, workspace, key, false, now_seconds, 60);

    if (status == NETHERNET_STATUS_OK) {
        status = identity_wrap(allocator, workspace, key, fingerprint, NETHERNET_IDENTITY_OFFLINE_DOMAIN,
                               (nethernet_text_output){.buffer = buffer, .capacity = capacity, .size = out_size});
    }

    identity_workspace_release(allocator, workspace);

    return status;
}

nethernet_status nethernet_identity_create_player(const nethernet_allocator *allocator, const char *token,
                                                  const nethernet_signing_key *key,
                                                  const uint8_t fingerprint[NETHERNET_SHA256_SIZE], const char *domain,
                                                  const nethernet_text_output output)
{
    char *buffer = output.buffer;
    const size_t capacity = output.capacity;
    size_t *out_size = output.size;

    if (token == NULL || key == NULL || !key->loaded || fingerprint == NULL || domain == NULL || out_size == NULL ||
        nethernet_bounded_length(token, NETHERNET_TEXT_LIMIT) >= NETHERNET_IDENTITY_TEXT_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    identity_workspace *workspace = identity_workspace_acquire(allocator);

    if (workspace == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    if (!NETHERNET_ARRAY_TEXT_COPY(workspace->token, token)) {
        identity_workspace_release(allocator, workspace);

        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    workspace->token_size = NETHERNET_ARRAY_TEXT_LENGTH(workspace->token);
    const nethernet_status status =
        identity_wrap(allocator, workspace, key, fingerprint, domain,
                      (nethernet_text_output){.buffer = buffer, .capacity = capacity, .size = out_size});
    identity_workspace_release(allocator, workspace);

    return status;
}

/* Decodes the attribute and extracts the token and the detached fingerprint signature. */
static nethernet_status identity_unwrap(identity_workspace *workspace, const char *text, const size_t size)
{
    size_t decoded = 0;
    size_t assertion_size = 0;

    if (size >= NETHERNET_IDENTITY_TEXT_LIMIT ||
        !nethernet_base64_decode(text, size, NETHERNET_BASE64_STANDARD, (uint8_t *)workspace->identity,
                                 sizeof(workspace->identity), &decoded) ||
        nethernet_json_parse(workspace->identity, decoded, workspace->outer_tokens, token_limit, &workspace->outer) !=
        NETHERNET_STATUS_OK ||
        !nethernet_json_string(&workspace->outer, nethernet_json_member(&workspace->outer, 0, ASSERTION_KEY_ASSERTION),
                               workspace->assertion, sizeof(workspace->assertion), &assertion_size) ||
        nethernet_json_parse(workspace->assertion, assertion_size, workspace->assertion_tokens, token_limit,
                             &workspace->assertion_document) != NETHERNET_STATUS_OK ||
        !nethernet_json_string(&workspace->assertion_document,
                               nethernet_json_member(&workspace->assertion_document, 0, ASSERTION_KEY_TOKEN),
                               workspace->token, sizeof(workspace->token), &workspace->token_size) ||
        !nethernet_json_string(&workspace->assertion_document,
                               nethernet_json_member(&workspace->assertion_document, 0, ASSERTION_KEY_FINGERPRINTS),
                               workspace->fingerprints, sizeof(workspace->fingerprints),
                               &workspace->fingerprints_size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}

/* Splits the token and parses its claims. */
static nethernet_status identity_read_claims(identity_workspace *workspace, nethernet_jws_parts *out_parts)
{
    if (nethernet_jws_split(workspace->token, workspace->token_size, out_parts) != NETHERNET_STATUS_OK ||
        !nethernet_jws_decode_payload(out_parts, workspace->claims, sizeof(workspace->claims),
                                      &workspace->claims_size) ||
        nethernet_json_parse(workspace->claims, workspace->claims_size, workspace->claim_tokens, token_limit,
                             &workspace->claim_document) != NETHERNET_STATUS_OK ||
        nethernet_json_type_of(&workspace->claim_document, 0) != NETHERNET_JSON_OBJECT) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}

static bool identity_time_valid(const nethernet_json_document *claims, const nethernet_player_check *check)
{
    int64_t value = 0;
    const size_t expires = nethernet_json_member(claims, 0, ASSERTION_KEY_EXP);
    const size_t not_before = nethernet_json_member(claims, 0, ASSERTION_KEY_NBF);

    /* The leeway goes to the side of the clock: a claim may hold any integer. */
    if (!nethernet_json_integer(claims, expires, &value) || value <= check->now_seconds - check->leeway_seconds) {
        return false;
    }

    return not_before == SIZE_MAX ||
           (nethernet_json_integer(claims, not_before, &value) && value <= check->now_seconds + check->leeway_seconds);
}

static size_t identity_trimmed_size(const char *text, const size_t size)
{
    return size > 0 && text[size - 1] == '/' ? size - 1 : size;
}

static bool identity_issuer_valid(const nethernet_json_document *claims, const char *issuer)
{
    char value[512];
    size_t size = 0;

    if (issuer == NULL) {
        return true;
    }

    const size_t expected = identity_trimmed_size(issuer, nethernet_bounded_length(issuer, NETHERNET_TEXT_LIMIT));
    size = nethernet_json_string(claims, nethernet_json_member(claims, 0, ASSERTION_KEY_ISS), value, sizeof(value),
                                 &size) ? size
                                        : 0;
    size = identity_trimmed_size(value, size);

    return size > 0 && size == expected && memcmp(value, issuer, size) == 0;
}

static bool identity_audience_valid(const nethernet_json_document *claims, const char *audience)
{
    char value[512];
    size_t size = 0;
    const size_t member = nethernet_json_member(claims, 0, ASSERTION_KEY_AUD);

    if (audience == NULL) {
        return true;
    }

    if (nethernet_json_type_of(claims, member) == NETHERNET_JSON_STRING) {
        return nethernet_json_string(claims, member, value, sizeof(value), &size) && strcmp(value, audience) == 0;
    }

    for (size_t position = 0;; ++position) {
        const size_t element = nethernet_json_element(claims, member, position);

        if (element == SIZE_MAX) {
            return false;
        }

        if (nethernet_json_string(claims, element, value, sizeof(value), &size) && strcmp(value, audience) == 0) {
            return true;
        }
    }
}

static bool identity_fingerprints_valid(const nethernet_allocator *allocator, identity_workspace *workspace,
                                        const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                        const nethernet_verification_key *key)
{
    nethernet_jws_parts parts;
    char encoded[2 * small_text];
    const size_t canonical_size = identity_canonical_fingerprint(fingerprint, workspace->canonical, small_text);
    const size_t encoded_size =
        nethernet_base64_encode(workspace->canonical, canonical_size, NETHERNET_BASE64_URL, encoded, sizeof(encoded));

    return nethernet_jws_split(workspace->fingerprints, workspace->fingerprints_size, &parts) == NETHERNET_STATUS_OK &&
           parts.payload_size == 0 && nethernet_jws_verify(allocator, &parts, encoded, encoded_size, key);
}

/* Reads "cpk" as a JWK object or as base64 DER SubjectPublicKeyInfo. */
static nethernet_status identity_claim_key(const nethernet_json_document *claims, nethernet_ec_public_point *point,
                                           nethernet_verification_key *out)
{
    const size_t member = nethernet_json_member(claims, 0, ASSERTION_KEY_CPK);
    nethernet_status status = NETHERNET_STATUS_MALFORMED;

    if (nethernet_json_type_of(claims, member) == NETHERNET_JSON_OBJECT) {
        status = nethernet_jwk_read_ec_point(claims, member, point);
    } else if (nethernet_json_type_of(claims, member) == NETHERNET_JSON_STRING) {
        char text[2 * NETHERNET_PUBLIC_KEY_INFO_LIMIT];
        uint8_t der[NETHERNET_PUBLIC_KEY_INFO_LIMIT];
        size_t text_size = 0;
        size_t der_size = 0;

        if (nethernet_json_string(claims, member, text, sizeof(text), &text_size) &&
            nethernet_base64_decode(text, text_size, NETHERNET_BASE64_STANDARD, der, sizeof(der), &der_size)) {
            status = nethernet_public_key_info_read(der, der_size, point);
        }
    }

    if (status != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return nethernet_ec_public_point_import(point, out) == NETHERNET_STATUS_OK ? NETHERNET_STATUS_OK
                                                                               : NETHERNET_STATUS_MALFORMED;
}

/* Decodes the attribute and the token, and imports the key the token names. */
static nethernet_status identity_open(identity_workspace *workspace, const char *text, const size_t size,
                                      nethernet_jws_parts *parts, nethernet_ec_public_point *point,
                                      nethernet_verification_key *key)
{
    nethernet_status status = identity_unwrap(workspace, text, size);

    if (status == NETHERNET_STATUS_OK) {
        status = identity_read_claims(workspace, parts);
    }

    return status == NETHERNET_STATUS_OK ? identity_claim_key(&workspace->claim_document, point, key) : status;
}

nethernet_status nethernet_identity_verify_host(const nethernet_allocator *allocator, const char *text,
                                                const size_t size, const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                                uint8_t out_thumbprint[NETHERNET_SHA256_SIZE])
{
    identity_workspace *workspace = identity_workspace_acquire(allocator);

    if (workspace == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_jws_parts parts;
    nethernet_ec_public_point point;
    nethernet_verification_key key = {.loaded = false};
    nethernet_status status = identity_open(workspace, text, size, &parts, &point, &key);

    if (status == NETHERNET_STATUS_OK && nethernet_jwk_ec_thumbprint(&point, out_thumbprint) != NETHERNET_STATUS_OK) {
        status = NETHERNET_STATUS_MALFORMED;
    }

    if (status == NETHERNET_STATUS_OK &&
        (!nethernet_jws_verify(allocator, &parts, parts.payload, parts.payload_size, &key) ||
         !identity_fingerprints_valid(allocator, workspace, fingerprint, &key))) {
        status = NETHERNET_STATUS_IDENTITY_REJECTED;
    }

    nethernet_verification_key_destroy(&key);
    identity_workspace_release(allocator, workspace);

    return status;
}

/* Checks the token signature and claims; self-signed tokens need only their own signature. Each signature costs
 * milliseconds, so a token that names a service key is never tried against its own. */
static nethernet_status identity_check_player_token(const nethernet_allocator *allocator, identity_workspace *workspace,
                                                    const nethernet_jws_parts *parts,
                                                    const nethernet_verification_key *key,
                                                    const nethernet_player_check *check,
                                                    nethernet_player_identity_kind *out_kind)
{
    nethernet_jws_header header;

    if (nethernet_jws_read_header(parts, &header) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const nethernet_verification_key *service =
        check->service_keys != NULL ? nethernet_jwk_set_find_named(check->service_keys, &header) : NULL;

    if (service == NULL && !check->service_only && header.algorithm == key->algorithm &&
        nethernet_jws_verify(allocator, parts, parts->payload, parts->payload_size, key)) {
        *out_kind = NETHERNET_PLAYER_IDENTITY_SELF_SIGNED;

        return NETHERNET_STATUS_OK;
    }

    if (service == NULL && check->service_keys != NULL) {
        service = nethernet_jwk_set_find(check->service_keys, &header);
    }

    if (service == NULL) {
        /* New keys may bring the one a token names, but none for a token that names no key. */
        const bool hopeless = check->service_only && check->service_keys != NULL && header.key_id[0] == '\0';

        return hopeless ? NETHERNET_STATUS_IDENTITY_REJECTED : NETHERNET_STATUS_WOULD_BLOCK;
    }

    if (!nethernet_jws_verify(allocator, parts, parts->payload, parts->payload_size, service) ||
        !identity_time_valid(&workspace->claim_document, check) ||
        !identity_issuer_valid(&workspace->claim_document, check->issuer) ||
        !identity_audience_valid(&workspace->claim_document, check->audience)) {
        return NETHERNET_STATUS_IDENTITY_REJECTED;
    }

    *out_kind = NETHERNET_PLAYER_IDENTITY_SERVICE;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_identity_verify_player(const nethernet_allocator *allocator, const char *text,
                                                  const size_t size, const uint8_t fingerprint[NETHERNET_SHA256_SIZE],
                                                  const nethernet_player_check *check,
                                                  nethernet_player_identity_kind *out_kind,
                                                  const nethernet_text_output claims_output)
{
    char *claims = claims_output.buffer;
    const size_t claims_capacity = claims_output.capacity;
    size_t *out_claims_size = claims_output.size;
    identity_workspace *workspace = identity_workspace_acquire(allocator);

    if (workspace == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_jws_parts parts;
    nethernet_ec_public_point point;
    nethernet_verification_key key = {.loaded = false};
    nethernet_status status = identity_open(workspace, text, size, &parts, &point, &key);

    if (status == NETHERNET_STATUS_OK) {
        status = identity_check_player_token(allocator, workspace, &parts, &key, check, out_kind);
    }

    if (status == NETHERNET_STATUS_OK && !identity_fingerprints_valid(allocator, workspace, fingerprint, &key)) {
        status = NETHERNET_STATUS_IDENTITY_REJECTED;
    }

    if (status == NETHERNET_STATUS_OK) {
        *out_claims_size = workspace->claims_size;

        if (claims == NULL || claims_capacity <= workspace->claims_size) {
            status = NETHERNET_STATUS_BUFFER_TOO_SMALL;
        } else {
            memcpy(claims, workspace->claims, workspace->claims_size + 1);
        }
    }

    nethernet_verification_key_destroy(&key);
    identity_workspace_release(allocator, workspace);

    return status;
}
