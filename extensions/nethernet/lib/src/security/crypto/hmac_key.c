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
 * @file hmac_key.c
 * @brief HMAC-SHA1 key held by the crypto library.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/hmac_key.h"

nethernet_status nethernet_hmac_key_import_sha1(nethernet_hmac_key *key, const void *secret, const size_t size)
{
    key->imported = false;

    if (secret == NULL || size == 0 || size > SIZE_MAX / 8) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
    psa_set_key_bits(&attributes, size * 8);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE | PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_HMAC(PSA_ALG_SHA_1));

    if (psa_import_key(&attributes, secret, size, &key->id) != PSA_SUCCESS) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    key->imported = true;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_hmac_key_compute(const nethernet_hmac_key *key, const void *data, const size_t size,
                                            uint8_t out_mac[NETHERNET_SHA1_SIZE])
{
    size_t written = 0;
    const psa_status_t result =
        psa_mac_compute(key->id, PSA_ALG_HMAC(PSA_ALG_SHA_1), data, size, out_mac, NETHERNET_SHA1_SIZE, &written);

    return result == PSA_SUCCESS && written == NETHERNET_SHA1_SIZE ? NETHERNET_STATUS_OK
                                                                   : NETHERNET_STATUS_CRYPTO_FAILURE;
}

bool nethernet_hmac_key_verify(const nethernet_hmac_key *key, const void *data, const size_t size,
                               const uint8_t mac[NETHERNET_SHA1_SIZE])
{
    return psa_mac_verify(key->id, PSA_ALG_HMAC(PSA_ALG_SHA_1), data, size, mac, NETHERNET_SHA1_SIZE) == PSA_SUCCESS;
}

void nethernet_hmac_key_destroy(nethernet_hmac_key *key)
{
    if (!key->imported) {
        return;
    }

    psa_destroy_key(key->id);
    key->imported = false;
}
