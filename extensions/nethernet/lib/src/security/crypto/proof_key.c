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
 * @file proof_key.c
 * @brief P-256 key pair that signs requests with ES256, the proof-of-possession key of Xbox Live devices.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/proof_key.h"

#include <string.h>

enum { proof_point_size = 1 + (2 * NETHERNET_EC_P256_COORDINATE_SIZE) };

nethernet_status nethernet_proof_key_generate(nethernet_proof_key *key)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, 256);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_256));

    psa_status_t status = psa_generate_key(&attributes, &key->id);
    uint8_t point[proof_point_size];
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

    key->point.algorithm = NETHERNET_SIGNATURE_ES256;
    key->point.size = NETHERNET_EC_P256_COORDINATE_SIZE;
    memcpy(key->point.x, point + 1, NETHERNET_EC_P256_COORDINATE_SIZE);
    memcpy(key->point.y, point + 1 + NETHERNET_EC_P256_COORDINATE_SIZE, NETHERNET_EC_P256_COORDINATE_SIZE);
    key->loaded = true;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_proof_key_sign(const nethernet_proof_key *key, const void *data, const size_t size,
                                          uint8_t out[NETHERNET_PROOF_KEY_SIGNATURE_SIZE])
{
    size_t written = 0;

    if (!key->loaded ||
        psa_sign_message(key->id, PSA_ALG_ECDSA(PSA_ALG_SHA_256), data, size, out, NETHERNET_PROOF_KEY_SIGNATURE_SIZE,
                         &written) != PSA_SUCCESS ||
        written != NETHERNET_PROOF_KEY_SIGNATURE_SIZE) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_proof_key_destroy(nethernet_proof_key *key)
{
    if (key->loaded) {
        psa_destroy_key(key->id);
        key->loaded = false;
    }
}
