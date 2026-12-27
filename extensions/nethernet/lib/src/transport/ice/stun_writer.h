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
 * @file stun_writer.h
 * @brief Builder of outgoing STUN messages, with integrity and fingerprint attributes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_STUN_WRITER_H
#define NETHERNET_TRANSPORT_ICE_STUN_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"
#include "core/encoding/byte_writer.h"
#include "security/crypto/hmac_key.h"
#include "transport/ice/stun_constants.h"

/**
 * @brief Message under construction in a caller-owned buffer.
 *
 * Attributes are appended in call order. A write that does not fit is remembered and reported by
 * nethernet_stun_writer_finish().
 */
typedef struct nethernet_stun_writer {
    nethernet_byte_writer bytes;                                /**< Destination. */
    uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE]; /**< Copy used for XOR encoding. */
} nethernet_stun_writer;

/**
 * @brief Starts a message.
 *
 * @param writer         Writer to initialize.
 * @param buffer         Destination; the finished message starts at its first byte.
 * @param capacity       Size of @p buffer.
 * @param type           Message type.
 * @param transaction_id Transaction identifier.
 */
void nethernet_stun_writer_begin(nethernet_stun_writer *writer, uint8_t *buffer, size_t capacity, uint16_t type,
                                 const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE]);

/**
 * @brief Appends an attribute and pads it to a multiple of four bytes with zeros.
 *
 * @param writer    Writer.
 * @param attribute Attribute code.
 * @param value     Value; may be null when @p size is zero.
 * @param size      Value size; at most 65535.
 */
void nethernet_stun_writer_add(nethernet_stun_writer *writer, uint16_t attribute, const void *value, size_t size);

/** @brief Appends a 32-bit attribute in network byte order. */
void nethernet_stun_writer_add_u32(nethernet_stun_writer *writer, uint16_t attribute, uint32_t value);

/** @brief Appends a 64-bit attribute in network byte order. */
void nethernet_stun_writer_add_u64(nethernet_stun_writer *writer, uint16_t attribute, uint64_t value);

/** @brief Appends an XOR-encoded address attribute. */
void nethernet_stun_writer_add_xor_address(nethernet_stun_writer *writer, uint16_t attribute,
                                           const nethernet_address *address);

/**
 * @brief Appends ERROR-CODE.
 *
 * @param writer Writer.
 * @param code   Error number from 300 to 699.
 * @param reason Null-terminated UTF-8 reason phrase.
 */
void nethernet_stun_writer_add_error_code(nethernet_stun_writer *writer, uint16_t code, const char *reason);

/**
 * @brief Appends MESSAGE-INTEGRITY computed over everything written so far.
 *
 * @param writer Writer.
 * @param key    HMAC-SHA1 key made from the password.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_BUFFER_TOO_SMALL or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_stun_writer_add_integrity(nethernet_stun_writer *writer, const nethernet_hmac_key *key);

/**
 * @brief Completes the header and optionally appends FINGERPRINT.
 *
 * @param writer      Writer.
 * @param fingerprint True to append FINGERPRINT.
 * @param out_size    Receives the size of the finished message.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_stun_writer_finish(nethernet_stun_writer *writer, bool fingerprint, size_t *out_size);

#endif /* NETHERNET_TRANSPORT_ICE_STUN_WRITER_H */
