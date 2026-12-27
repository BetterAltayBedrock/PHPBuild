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
 * @file verification_key.c
 * @brief Public key that verifies JWS signatures.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/verification_key.h"

#include <string.h>

#include "core/encoding/byte_writer.h"
#include "security/crypto/ec_public_point.h"

/* DER tags, and the marks of a length that takes one or two bytes more. */
#define VERIFICATION_DER_INTEGER    0x02u
#define VERIFICATION_DER_SEQUENCE   0x30u
#define VERIFICATION_DER_LENGTH_ONE 0x81u
#define VERIFICATION_DER_LENGTH_TWO 0x82u

/* Mark of an uncompressed curve point: both coordinates follow (SEC 1). */
#define VERIFICATION_POINT_UNCOMPRESSED 0x04u

enum { rsa_der_limit = 600 };

static psa_algorithm_t verification_algorithm(const nethernet_signature_algorithm algorithm)
{
    switch (algorithm) {
    case NETHERNET_SIGNATURE_ES256:
        return PSA_ALG_ECDSA(PSA_ALG_SHA_256);
    case NETHERNET_SIGNATURE_ES384:
        return PSA_ALG_ECDSA(PSA_ALG_SHA_384);
    default:
        return PSA_ALG_RSA_PKCS1V15_SIGN(PSA_ALG_SHA_256);
    }
}

static nethernet_status verification_import(nethernet_verification_key *key,
                                            const nethernet_signature_algorithm algorithm, const psa_key_type_t type,
                                            const uint8_t *data, const size_t size)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, type);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attributes, verification_algorithm(algorithm));
    key->loaded = psa_import_key(&attributes, data, size, &key->id) == PSA_SUCCESS;
    key->algorithm = algorithm;

    return key->loaded ? NETHERNET_STATUS_OK : NETHERNET_STATUS_CRYPTO_FAILURE;
}

nethernet_status nethernet_verification_key_import_ec(nethernet_verification_key *key,
                                                      const nethernet_signature_algorithm algorithm, const uint8_t *x,
                                                      const uint8_t *y, const size_t size)
{
    uint8_t point[1 + (2 * NETHERNET_EC_COORDINATE_LIMIT)];
    const size_t expected = algorithm == NETHERNET_SIGNATURE_ES256 ? NETHERNET_EC_P256_COORDINATE_SIZE
                                                                   : NETHERNET_EC_P384_COORDINATE_SIZE;
    key->loaded = false;

    if (algorithm == NETHERNET_SIGNATURE_RS256 || size != expected || x == NULL || y == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    point[0] = VERIFICATION_POINT_UNCOMPRESSED;
    memcpy(point + 1, x, size);
    memcpy(point + 1 + size, y, size);

    return verification_import(key, algorithm, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1), point,
                               1 + (2 * size));
}

static void verification_der_length(nethernet_byte_writer *writer, const size_t length)
{
    if (length < 0x80) {
        nethernet_byte_writer_u8(writer, (uint8_t)length);
    } else if (length < 0x100) {
        nethernet_byte_writer_u8(writer, VERIFICATION_DER_LENGTH_ONE);
        nethernet_byte_writer_u8(writer, (uint8_t)length);
    } else {
        nethernet_byte_writer_u8(writer, VERIFICATION_DER_LENGTH_TWO);
        nethernet_byte_writer_u16be(writer, (uint16_t)length);
    }
}

static size_t verification_der_length_size(const size_t length)
{
    if (length < 0x80) {
        return 1;
    }

    return length < 0x100 ? 2 : 3;
}

static void verification_strip(const uint8_t **bytes, size_t *size)
{
    while (*size > 1 && (*bytes)[0] == 0) {
        ++*bytes;
        --*size;
    }
}

static size_t verification_integer_size(const uint8_t *bytes, const size_t size)
{
    const size_t content = size + ((bytes[0] & 0x80u) != 0 ? 1u : 0u);

    return 1 + verification_der_length_size(content) + content;
}

static void verification_der_integer(nethernet_byte_writer *writer, const uint8_t *bytes, const size_t size)
{
    const bool pad = (bytes[0] & 0x80u) != 0;
    nethernet_byte_writer_u8(writer, VERIFICATION_DER_INTEGER);
    verification_der_length(writer, size + (pad ? 1u : 0u));

    if (pad) {
        nethernet_byte_writer_u8(writer, 0);
    }

    nethernet_byte_writer_bytes(writer, bytes, size);
}

nethernet_status nethernet_verification_key_import_rsa(nethernet_verification_key *key, const uint8_t *modulus,
                                                       size_t modulus_size, const uint8_t *exponent,
                                                       size_t exponent_size)
{
    key->loaded = false;

    if (modulus == NULL || exponent == NULL || modulus_size == 0 || exponent_size == 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    verification_strip(&modulus, &modulus_size);
    verification_strip(&exponent, &exponent_size);

    if (modulus_size < 256 || modulus_size > 512 || exponent_size > 8) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    /* RSAPublicKey ::= SEQUENCE { modulus INTEGER, publicExponent INTEGER } */
    uint8_t der[rsa_der_limit];
    const size_t content =
        verification_integer_size(modulus, modulus_size) + verification_integer_size(exponent, exponent_size);
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, der, sizeof(der));
    nethernet_byte_writer_u8(&writer, VERIFICATION_DER_SEQUENCE);
    verification_der_length(&writer, content);
    verification_der_integer(&writer, modulus, modulus_size);
    verification_der_integer(&writer, exponent, exponent_size);

    if (nethernet_byte_writer_failed(&writer)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    return verification_import(key, NETHERNET_SIGNATURE_RS256, PSA_KEY_TYPE_RSA_PUBLIC_KEY, der,
                               nethernet_byte_writer_size(&writer));
}

bool nethernet_verification_key_verify(const nethernet_verification_key *key, const void *data, const size_t size,
                                       const uint8_t *signature, const size_t signature_size)
{
    if (!key->loaded || signature == NULL) {
        return false;
    }

    return psa_verify_message(key->id, verification_algorithm(key->algorithm), data, size, signature, signature_size) ==
           PSA_SUCCESS;
}

void nethernet_verification_key_destroy(nethernet_verification_key *key)
{
    if (key->loaded) {
        psa_destroy_key(key->id);
        key->loaded = false;
    }
}
