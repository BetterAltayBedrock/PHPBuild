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
 * @file jwk.c
 * @brief JSON Web Keys.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/jose/jwk.h"

#include <string.h>

#include "core/encoding/base64.h"
#include "core/encoding/bounded_text.h"
#include "security/jose/jose_names.h"

enum { member_limit = 1024 };

static bool jwk_text(const nethernet_json_document *document, const size_t object, const char *name, char *buffer,
                     const size_t capacity)
{
    size_t size = 0;

    return nethernet_json_string(document, nethernet_json_member(document, object, name), buffer, capacity, &size);
}

static bool jwk_bytes(const nethernet_json_document *document, const size_t object, const char *name, uint8_t *out,
                      const size_t capacity, size_t *out_size)
{
    char text[member_limit];

    return jwk_text(document, object, name, text, sizeof(text)) &&
           nethernet_base64_decode(text, nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT), NETHERNET_BASE64_URL,
                                   out, capacity, out_size);
}

nethernet_status nethernet_jwk_read_ec_point(const nethernet_json_document *document, const size_t object,
                                             nethernet_ec_public_point *out)
{
    char curve[16];
    size_t x_size = 0;
    size_t y_size = 0;

    if (!jwk_text(document, object, NETHERNET_JOSE_KEY_CRV, curve, sizeof(curve)) ||
        !jwk_bytes(document, object, NETHERNET_JOSE_KEY_X, out->x, sizeof(out->x), &x_size) ||
        !jwk_bytes(document, object, NETHERNET_JOSE_KEY_Y, out->y, sizeof(out->y), &y_size) || x_size != y_size) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (strcmp(curve, NETHERNET_JOSE_VALUE_P_256) == 0 && x_size == NETHERNET_EC_P256_COORDINATE_SIZE) {
        out->algorithm = NETHERNET_SIGNATURE_ES256;
    } else if (strcmp(curve, NETHERNET_JOSE_VALUE_P_384) == 0 && x_size == NETHERNET_EC_P384_COORDINATE_SIZE) {
        out->algorithm = NETHERNET_SIGNATURE_ES384;
    } else {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    out->size = x_size;

    return NETHERNET_STATUS_OK;
}

static nethernet_status jwk_import_ec(const nethernet_json_document *document, const size_t object,
                                      nethernet_verification_key *out)
{
    nethernet_ec_public_point point;
    const nethernet_status status = nethernet_jwk_read_ec_point(document, object, &point);

    return status == NETHERNET_STATUS_OK ? nethernet_ec_public_point_import(&point, out) : status;
}

static nethernet_status jwk_import_rsa(const nethernet_json_document *document, const size_t object,
                                       nethernet_verification_key *out)
{
    uint8_t modulus[513];
    uint8_t exponent[8];
    size_t modulus_size = 0;
    size_t exponent_size = 0;

    if (!jwk_bytes(document, object, NETHERNET_JOSE_KEY_N, modulus, sizeof(modulus), &modulus_size) ||
        !jwk_bytes(document, object, NETHERNET_JOSE_KEY_E, exponent, sizeof(exponent), &exponent_size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return nethernet_verification_key_import_rsa(out, modulus, modulus_size, exponent, exponent_size);
}

nethernet_status nethernet_jwk_import(const nethernet_json_document *document, const size_t object,
                                      nethernet_verification_key *out)
{
    char type[8];
    char algorithm[8];
    out->loaded = false;

    if (nethernet_json_type_of(document, object) != NETHERNET_JSON_OBJECT ||
        !jwk_text(document, object, NETHERNET_JOSE_KEY_KTY, type, 8)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_status status = NETHERNET_STATUS_INVALID_ARGUMENT;

    if (strcmp(type, NETHERNET_JOSE_VALUE_EC) == 0) {
        status = jwk_import_ec(document, object, out);
    } else if (strcmp(type, NETHERNET_JOSE_VALUE_RSA) == 0) {
        status = jwk_import_rsa(document, object, out);
    }

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    static const char *const names[] = {NETHERNET_JOSE_VALUE_ES256, NETHERNET_JOSE_VALUE_ES384,
                                        NETHERNET_JOSE_VALUE_RS256};
    const bool declared = jwk_text(document, object, NETHERNET_JOSE_KEY_ALG, algorithm, sizeof(algorithm));

    if (declared && strcmp(algorithm, names[out->algorithm]) != 0) {
        nethernet_verification_key_destroy(out);

        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    return NETHERNET_STATUS_OK;
}

static void jwk_write_coordinate(nethernet_json_writer *writer, const uint8_t *coordinate, const size_t size)
{
    char text[64];
    const size_t text_size = nethernet_base64_encode(coordinate, size, NETHERNET_BASE64_URL, text, sizeof(text));
    nethernet_json_writer_string_bytes(writer, text, text_size);
}

void nethernet_jwk_write_point(nethernet_json_writer *writer, const nethernet_ec_public_point *point)
{
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_CRV);
    nethernet_json_writer_string(writer,
                                 point->algorithm == NETHERNET_SIGNATURE_ES256 ? NETHERNET_JOSE_VALUE_P_256
                                                                              : NETHERNET_JOSE_VALUE_P_384);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_KTY);
    nethernet_json_writer_string(writer, NETHERNET_JOSE_VALUE_EC);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_X);
    jwk_write_coordinate(writer, point->x, point->size);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_Y);
    jwk_write_coordinate(writer, point->y, point->size);
    nethernet_json_writer_end_object(writer);
}

void nethernet_jwk_write_public(nethernet_json_writer *writer, const nethernet_signing_key *key)
{
    nethernet_ec_public_point point;
    nethernet_signing_key_public_point(key, &point);
    nethernet_jwk_write_point(writer, &point);
}

nethernet_status nethernet_jwk_ec_thumbprint(const nethernet_ec_public_point *point, uint8_t out[NETHERNET_SHA256_SIZE])
{
    char canonical[256];
    size_t size = 0;
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, canonical, sizeof(canonical));
    nethernet_jwk_write_point(&writer, point);

    if (nethernet_json_writer_finish(&writer, &size) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    return nethernet_digest_sha256(canonical, size, out);
}
