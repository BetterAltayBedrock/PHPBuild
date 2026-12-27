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
 * @file signing_key.c
 * @brief ECDSA P-384 key pair that signs with ES384.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/signing_key.h"

#include <string.h>

enum { point_size = 1 + (2 * NETHERNET_SIGNING_KEY_COORDINATE_SIZE) };

static void signing_key_attributes(psa_key_attributes_t *attributes)
{
    psa_set_key_type(attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(attributes, 384);
    psa_set_key_usage_flags(attributes, PSA_KEY_USAGE_SIGN_MESSAGE | PSA_KEY_USAGE_EXPORT);
    psa_set_key_algorithm(attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_384));
}

static nethernet_status signing_key_finish(nethernet_signing_key *key, psa_status_t status)
{
    uint8_t point[point_size];
    size_t size = 0;

    if (status == PSA_SUCCESS) {
        status = psa_export_public_key(key->id, point, sizeof(point), &size);

        if (status != PSA_SUCCESS || size != sizeof(point)) {
            psa_destroy_key(key->id);
            status = PSA_ERROR_GENERIC_ERROR;
        }
    }

    if (status != PSA_SUCCESS) {
        key->loaded = false;

        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    memcpy(key->x, point + 1, NETHERNET_SIGNING_KEY_COORDINATE_SIZE);
    memcpy(key->y, point + 1 + NETHERNET_SIGNING_KEY_COORDINATE_SIZE, NETHERNET_SIGNING_KEY_COORDINATE_SIZE);
    key->loaded = true;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_signing_key_generate(nethernet_signing_key *key)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    signing_key_attributes(&attributes);

    return signing_key_finish(key, psa_generate_key(&attributes, &key->id));
}

nethernet_status nethernet_signing_key_import(nethernet_signing_key *key,
                                              const uint8_t scalar[NETHERNET_SIGNING_KEY_PRIVATE_SIZE])
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    signing_key_attributes(&attributes);

    return signing_key_finish(key, psa_import_key(&attributes, scalar, NETHERNET_SIGNING_KEY_PRIVATE_SIZE, &key->id));
}

nethernet_status nethernet_signing_key_export(const nethernet_signing_key *key,
                                              uint8_t out[NETHERNET_SIGNING_KEY_PRIVATE_SIZE])
{
    size_t size = 0;

    if (!key->loaded || psa_export_key(key->id, out, NETHERNET_SIGNING_KEY_PRIVATE_SIZE, &size) != PSA_SUCCESS ||
        size != NETHERNET_SIGNING_KEY_PRIVATE_SIZE) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_signing_key_sign(const nethernet_signing_key *key, const void *data, const size_t size,
                                            uint8_t out[NETHERNET_SIGNING_KEY_SIGNATURE_SIZE])
{
    size_t written = 0;

    if (!key->loaded ||
        psa_sign_message(key->id, PSA_ALG_ECDSA(PSA_ALG_SHA_384), data, size, out, NETHERNET_SIGNING_KEY_SIGNATURE_SIZE,
                         &written) != PSA_SUCCESS ||
        written != NETHERNET_SIGNING_KEY_SIGNATURE_SIZE) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_signing_key_public_point(const nethernet_signing_key *key, nethernet_ec_public_point *out)
{
    out->algorithm = NETHERNET_SIGNATURE_ES384;
    out->size = NETHERNET_SIGNING_KEY_COORDINATE_SIZE;
    memcpy(out->x, key->x, NETHERNET_SIGNING_KEY_COORDINATE_SIZE);
    memcpy(out->y, key->y, NETHERNET_SIGNING_KEY_COORDINATE_SIZE);
}

void nethernet_signing_key_destroy(nethernet_signing_key *key)
{
    if (key->loaded) {
        psa_destroy_key(key->id);
        key->loaded = false;
    }
}
