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
 * @file stun_message.h
 * @brief Read-only view of a received STUN message, with integrity and fingerprint checks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_STUN_MESSAGE_H
#define NETHERNET_TRANSPORT_ICE_STUN_MESSAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"
#include "security/crypto/hmac_key.h"
#include "transport/ice/stun_constants.h"

/** @brief Parsed message; refers to the bytes it was parsed from. */
typedef struct nethernet_stun_message {
    const uint8_t *data;                                        /**< Whole message. */
    size_t size;                                                /**< Size of the message. */
    uint16_t type;                                              /**< Message type. */
    uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE]; /**< Transaction identifier. */
    size_t attributes_end;   /**< End of the attributes covered by integrity, or of all attributes. */
    size_t integrity_offset; /**< Offset of MESSAGE-INTEGRITY; zero when absent. */
    bool has_fingerprint;    /**< A valid FINGERPRINT closes the message. */
} nethernet_stun_message;

/**
 * @brief Tells STUN apart from DTLS and other traffic sharing a socket.
 *
 * @param data Received datagram.
 * @param size Datagram size.
 * @return True when the datagram has the shape of a STUN message.
 */
bool nethernet_stun_message_is_stun(const uint8_t *data, size_t size);

/**
 * @brief Parses and validates a message.
 *
 * Checks the header, the layout of every attribute and, when present, the FINGERPRINT. Only a
 * FINGERPRINT may follow MESSAGE-INTEGRITY.
 *
 * @param data        Message bytes; must outlive the view.
 * @param size        Message size.
 * @param out_message Receives the view.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_stun_message_parse(const uint8_t *data, size_t size, nethernet_stun_message *out_message);

/**
 * @brief Finds the first occurrence of an attribute protected by the message integrity.
 *
 * @param message    Parsed message.
 * @param attribute  Attribute code.
 * @param out_value  Receives the value, without padding.
 * @param out_size   Receives the value size.
 * @return True when the attribute is present.
 */
bool nethernet_stun_message_find(const nethernet_stun_message *message, uint16_t attribute, const uint8_t **out_value,
                                 size_t *out_size);

/** @brief Reads a 32-bit attribute; false when absent or of another size. */
bool nethernet_stun_message_read_u32(const nethernet_stun_message *message, uint16_t attribute, uint32_t *out_value);

/** @brief Reads a 64-bit attribute; false when absent or of another size. */
bool nethernet_stun_message_read_u64(const nethernet_stun_message *message, uint16_t attribute, uint64_t *out_value);

/**
 * @brief Reads an XOR-encoded address attribute.
 *
 * @param message     Parsed message.
 * @param attribute   Attribute code, such as NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS.
 * @param out_address Receives the decoded address.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED or NETHERNET_STATUS_CLOSED when absent.
 */
nethernet_status nethernet_stun_message_read_xor_address(const nethernet_stun_message *message, uint16_t attribute,
                                                         nethernet_address *out_address);

/** @brief Reads ERROR-CODE as a three-digit number; false when absent or malformed. */
bool nethernet_stun_message_read_error_code(const nethernet_stun_message *message, uint16_t *out_code);

/**
 * @brief Verifies MESSAGE-INTEGRITY with a short-term credential.
 *
 * @param message Parsed message.
 * @param key     HMAC-SHA1 key made from the password.
 * @return True when the attribute is present and correct.
 */
bool nethernet_stun_message_check_integrity(const nethernet_stun_message *message, const nethernet_hmac_key *key);

#endif /* NETHERNET_TRANSPORT_ICE_STUN_MESSAGE_H */
