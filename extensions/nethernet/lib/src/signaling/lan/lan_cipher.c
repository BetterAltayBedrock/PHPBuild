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
 * @file lan_cipher.c
 * @brief Protection of LAN datagrams: AES-256-ECB with PKCS#7 padding and an HMAC-SHA256 of the plain payload.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/lan/lan_cipher.h"

#include <string.h>

#include "security/crypto/digest.h"
#include "security/crypto/secure_zero.h"

#define LAN_APPLICATION_ID 0xdeadbeefu

static nethernet_status lan_cipher_import(const uint8_t secret[NETHERNET_SHA256_SIZE], const psa_key_type_t type,
                                          const psa_key_usage_t usage, const psa_algorithm_t algorithm,
                                          mbedtls_svc_key_id_t *out)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, type);
    psa_set_key_bits(&attributes, NETHERNET_SHA256_SIZE * 8);
    psa_set_key_usage_flags(&attributes, usage);
    psa_set_key_algorithm(&attributes, algorithm);

    return psa_import_key(&attributes, secret, NETHERNET_SHA256_SIZE, out) == PSA_SUCCESS
               ? NETHERNET_STATUS_OK
               : NETHERNET_STATUS_CRYPTO_FAILURE;
}

/* Processes whole blocks through a staging block, so input and output may be the same buffer. */
static bool lan_cipher_blocks(const mbedtls_svc_key_id_t key, const bool encrypt, const uint8_t *input, uint8_t *output,
                              const size_t size)
{
    psa_cipher_operation_t operation = PSA_CIPHER_OPERATION_INIT;
    psa_status_t result = encrypt ? psa_cipher_encrypt_setup(&operation, key, PSA_ALG_ECB_NO_PADDING)
                                  : psa_cipher_decrypt_setup(&operation, key, PSA_ALG_ECB_NO_PADDING);

    for (size_t offset = 0; offset < size; offset += NETHERNET_LAN_BLOCK_SIZE) {
        uint8_t block[NETHERNET_LAN_BLOCK_SIZE];
        size_t written = 0;

        if (result != PSA_SUCCESS) {
            break;
        }

        memcpy(block, input + offset, NETHERNET_LAN_BLOCK_SIZE);
        result = psa_cipher_update(&operation, block, sizeof(block), output + offset, NETHERNET_LAN_BLOCK_SIZE,
                                   &written);

        if (result == PSA_SUCCESS && written != NETHERNET_LAN_BLOCK_SIZE) {
            result = PSA_ERROR_GENERIC_ERROR;
        }
    }

    size_t tail = 0;
    uint8_t rest[NETHERNET_LAN_BLOCK_SIZE];
    result = result == PSA_SUCCESS ? psa_cipher_finish(&operation, rest, sizeof(rest), &tail) : result;
    psa_cipher_abort(&operation);

    return result == PSA_SUCCESS && tail == 0;
}

nethernet_status nethernet_lan_cipher_init(nethernet_lan_cipher *cipher)
{
    uint8_t identifier[8] = {0};
    uint8_t secret[NETHERNET_SHA256_SIZE];
    cipher->loaded = false;

    for (size_t index = 0; index < 4; ++index) {
        identifier[index] = (uint8_t)(LAN_APPLICATION_ID >> (8 * index));
    }

    nethernet_status status = nethernet_digest_sha256(identifier, sizeof(identifier), secret);

    if (status == NETHERNET_STATUS_OK) {
        status = lan_cipher_import(secret, PSA_KEY_TYPE_AES, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT,
                                   PSA_ALG_ECB_NO_PADDING, &cipher->encryption);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = lan_cipher_import(secret, PSA_KEY_TYPE_HMAC, PSA_KEY_USAGE_SIGN_MESSAGE | PSA_KEY_USAGE_VERIFY_MESSAGE,
                                   PSA_ALG_HMAC(PSA_ALG_SHA_256), &cipher->mac);

        if (status != NETHERNET_STATUS_OK) {
            psa_destroy_key(cipher->encryption);
        }
    }

    nethernet_secure_zero(secret, sizeof(secret));
    cipher->loaded = status == NETHERNET_STATUS_OK;

    return status;
}

void nethernet_lan_cipher_destroy(nethernet_lan_cipher *cipher)
{
    if (cipher->loaded) {
        psa_destroy_key(cipher->encryption);
        psa_destroy_key(cipher->mac);
        cipher->loaded = false;
    }
}

size_t nethernet_lan_cipher_sealed_size(const size_t size)
{
    return NETHERNET_LAN_MAC_SIZE + (((size / NETHERNET_LAN_BLOCK_SIZE) + 1) * NETHERNET_LAN_BLOCK_SIZE);
}

nethernet_status nethernet_lan_cipher_seal(const nethernet_lan_cipher *cipher, const uint8_t *payload,
                                           const size_t size, uint8_t *out, const size_t capacity, size_t *out_size)
{
    const size_t sealed = nethernet_lan_cipher_sealed_size(size);
    const size_t padded = sealed - NETHERNET_LAN_MAC_SIZE;
    size_t written = 0;

    if (capacity < sealed) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    if (psa_mac_compute(cipher->mac, PSA_ALG_HMAC(PSA_ALG_SHA_256), payload, size, out, NETHERNET_LAN_MAC_SIZE,
                        &written) != PSA_SUCCESS) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    uint8_t *body = out + NETHERNET_LAN_MAC_SIZE;
    memcpy(body, payload, size);
    memset(body + size, (int)(padded - size), padded - size);

    if (!lan_cipher_blocks(cipher->encryption, true, body, body, padded)) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    *out_size = sealed;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_lan_cipher_open(const nethernet_lan_cipher *cipher, const uint8_t *datagram,
                                           const size_t size, uint8_t *out, const size_t capacity, size_t *out_size)
{
    const size_t body = size > NETHERNET_LAN_MAC_SIZE ? size - NETHERNET_LAN_MAC_SIZE : 0;

    if (body == 0 || body % NETHERNET_LAN_BLOCK_SIZE != 0) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (capacity < body) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    if (!lan_cipher_blocks(cipher->encryption, false, datagram + NETHERNET_LAN_MAC_SIZE, out, body)) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    const uint8_t padding = out[body - 1];
    bool padding_valid = padding >= 1 && padding <= NETHERNET_LAN_BLOCK_SIZE;
    const size_t padding_checked = padding_valid ? padding : 0;

    for (size_t index = 0; index < padding_checked; ++index) {
        padding_valid = padding_valid && out[body - 1 - index] == padding;
    }

    if (!padding_valid) {
        return NETHERNET_STATUS_MALFORMED;
    }

    *out_size = body - padding;

    if (psa_mac_verify(cipher->mac, PSA_ALG_HMAC(PSA_ALG_SHA_256), out, *out_size, datagram, NETHERNET_LAN_MAC_SIZE) !=
        PSA_SUCCESS) {
        return NETHERNET_STATUS_IDENTITY_REJECTED;
    }

    return NETHERNET_STATUS_OK;
}
