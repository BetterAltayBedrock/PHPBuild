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
 * @file lan_cipher.h
 * @brief Protection of LAN datagrams: AES-256-ECB with PKCS#7 padding and an HMAC-SHA256 of the plain payload.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_LAN_LAN_CIPHER_H
#define NETHERNET_SIGNALING_LAN_LAN_CIPHER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <psa/crypto.h>

#include "nethernet/status.h"

#define NETHERNET_LAN_MAC_SIZE   32u /**< HMAC-SHA256 that leads every datagram. */
#define NETHERNET_LAN_BLOCK_SIZE 16u /**< AES block. */

/**
 * @brief Keys of the LAN scheme. Both derive from SHA-256 of the little-endian 64-bit application identifier
 * 0xDEADBEEF, so every game on the network shares them: the scheme hides datagrams from casual observers only.
 */
typedef struct nethernet_lan_cipher {
    mbedtls_svc_key_id_t encryption; /**< AES-256 key. */
    mbedtls_svc_key_id_t mac;        /**< HMAC-SHA256 key. */
    bool loaded;                     /**< True between init and destroy. */
} nethernet_lan_cipher;

/**
 * @brief Imports the keys.
 *
 * @param cipher Cipher to initialize.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_lan_cipher_init(nethernet_lan_cipher *cipher);

/** @brief Releases the keys; an uninitialized cipher is ignored. */
void nethernet_lan_cipher_destroy(nethernet_lan_cipher *cipher);

/** @brief Returns the datagram size that carries a payload of @p size bytes. */
size_t nethernet_lan_cipher_sealed_size(size_t size);

/**
 * @brief Builds a datagram: the MAC of the payload followed by the encrypted, padded payload.
 *
 * @param cipher   Cipher.
 * @param payload  Plain payload.
 * @param size     Payload size.
 * @param out      Destination.
 * @param capacity Destination size, at least nethernet_lan_cipher_sealed_size(@p size).
 * @param out_size Receives the datagram size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_BUFFER_TOO_SMALL or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_lan_cipher_seal(const nethernet_lan_cipher *cipher, const uint8_t *payload, size_t size,
                                           uint8_t *out, size_t capacity, size_t *out_size);

/**
 * @brief Decrypts a datagram and checks its MAC.
 *
 * @param cipher   Cipher.
 * @param datagram Datagram.
 * @param size     Datagram size.
 * @param out      Receives the plain payload.
 * @param capacity Destination size; the datagram size always fits.
 * @param out_size Receives the payload size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED for bad lengths or padding,
 * NETHERNET_STATUS_IDENTITY_REJECTED for
 *         a wrong MAC, NETHERNET_STATUS_BUFFER_TOO_SMALL or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_lan_cipher_open(const nethernet_lan_cipher *cipher, const uint8_t *datagram, size_t size,
                                           uint8_t *out, size_t capacity, size_t *out_size);

#endif /* NETHERNET_SIGNALING_LAN_LAN_CIPHER_H */
