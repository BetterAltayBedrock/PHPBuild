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
 * @file stun_message.c
 * @brief Read-only view of a received STUN message, with integrity and fingerprint checks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/ice/stun_message.h"

#include <string.h>

#include "core/encoding/byte_reader.h"
#include "core/encoding/crc32.h"

#define STUN_ATTRIBUTE_HEADER_SIZE 4u
#define STUN_INTEGRITY_SIZE        20u
#define STUN_FINGERPRINT_SIZE      4u

static size_t stun_message_padded(const size_t size)
{
    return (size + 3u) & ~(size_t)3u;
}

static uint16_t stun_message_u16(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)(bytes[0] << 8) | bytes[1]);
}

static uint32_t stun_message_u32(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | bytes[3];
}

bool nethernet_stun_message_is_stun(const uint8_t *data, const size_t size)
{
    if (data == NULL || size < NETHERNET_STUN_HEADER_SIZE || (data[0] & 0xc0u) != 0) {
        return false;
    }

    const size_t length = stun_message_u16(data + 2);

    return length % 4 == 0 && size == NETHERNET_STUN_HEADER_SIZE + length &&
           stun_message_u32(data + 4) == NETHERNET_STUN_MAGIC_COOKIE;
}

static bool stun_message_check_fingerprint(const uint8_t *data, const size_t offset)
{
    const uint32_t expected = nethernet_crc32_compute(data, offset) ^ NETHERNET_STUN_FINGERPRINT_XOR;

    return stun_message_u32(data + offset + STUN_ATTRIBUTE_HEADER_SIZE) == expected;
}

nethernet_status nethernet_stun_message_parse(const uint8_t *data, const size_t size,
                                              nethernet_stun_message *out_message)
{
    if (!nethernet_stun_message_is_stun(data, size) || size > NETHERNET_STUN_MESSAGE_LIMIT) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_stun_message message = {.data = data, .size = size, .type = stun_message_u16(data)};
    memcpy(message.transaction_id, data + 8, NETHERNET_STUN_TRANSACTION_ID_SIZE);
    size_t offset = NETHERNET_STUN_HEADER_SIZE;

    while (offset < size) {
        if (size - offset < STUN_ATTRIBUTE_HEADER_SIZE) {
            return NETHERNET_STATUS_MALFORMED;
        }

        const uint16_t type = stun_message_u16(data + offset);
        const size_t length = stun_message_u16(data + offset + 2);
        const size_t span = STUN_ATTRIBUTE_HEADER_SIZE + stun_message_padded(length);

        if (span > size - offset) {
            return NETHERNET_STATUS_MALFORMED;
        }

        if (type == NETHERNET_STUN_ATTRIBUTE_FINGERPRINT) {
            /* FINGERPRINT closes the message and covers everything before it. */
            if (length != STUN_FINGERPRINT_SIZE || offset + span != size ||
                !stun_message_check_fingerprint(data, offset)) {
                return NETHERNET_STATUS_MALFORMED;
            }

            message.has_fingerprint = true;
        } else if (message.integrity_offset != 0) {
            return NETHERNET_STATUS_MALFORMED;
        } else if (type == NETHERNET_STUN_ATTRIBUTE_MESSAGE_INTEGRITY) {
            if (length != STUN_INTEGRITY_SIZE) {
                return NETHERNET_STATUS_MALFORMED;
            }

            message.integrity_offset = offset;
        }

        if (message.integrity_offset == 0 && !message.has_fingerprint) {
            message.attributes_end = offset + span;
        }

        offset += span;
    }

    if (message.attributes_end == 0) {
        message.attributes_end = NETHERNET_STUN_HEADER_SIZE;
    }

    *out_message = message;

    return NETHERNET_STATUS_OK;
}

bool nethernet_stun_message_find(const nethernet_stun_message *message, const uint16_t attribute,
                                 const uint8_t **out_value, size_t *out_size)
{
    size_t offset = NETHERNET_STUN_HEADER_SIZE;

    while (offset < message->attributes_end) {
        const uint16_t type = stun_message_u16(message->data + offset);
        const size_t length = stun_message_u16(message->data + offset + 2);

        if (type == attribute) {
            *out_value = message->data + offset + STUN_ATTRIBUTE_HEADER_SIZE;
            *out_size = length;

            return true;
        }

        offset += STUN_ATTRIBUTE_HEADER_SIZE + stun_message_padded(length);
    }

    return false;
}

bool nethernet_stun_message_read_u32(const nethernet_stun_message *message, const uint16_t attribute,
                                     uint32_t *out_value)
{
    const uint8_t *value = NULL;
    size_t size = 0;

    if (!nethernet_stun_message_find(message, attribute, &value, &size) || size != 4) {
        return false;
    }

    *out_value = stun_message_u32(value);

    return true;
}

bool nethernet_stun_message_read_u64(const nethernet_stun_message *message, const uint16_t attribute,
                                     uint64_t *out_value)
{
    const uint8_t *value = NULL;
    size_t size = 0;

    if (!nethernet_stun_message_find(message, attribute, &value, &size) || size != 8) {
        return false;
    }

    *out_value = ((uint64_t)stun_message_u32(value) << 32) | stun_message_u32(value + 4);

    return true;
}

nethernet_status nethernet_stun_message_read_xor_address(const nethernet_stun_message *message,
                                                         const uint16_t attribute, nethernet_address *out_address)
{
    const uint8_t *value = NULL;
    size_t size = 0;

    if (!nethernet_stun_message_find(message, attribute, &value, &size)) {
        return NETHERNET_STATUS_CLOSED;
    }

    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, value, size);
    nethernet_byte_reader_skip(&reader, 1);
    const uint8_t family = nethernet_byte_reader_u8(&reader);
    const uint16_t port = (uint16_t)(nethernet_byte_reader_u16be(&reader) ^ (NETHERNET_STUN_MAGIC_COOKIE >> 16));
    uint8_t mask[16] = {NETHERNET_STUN_MAGIC_COOKIE_BYTES};
    memcpy(mask + 4, message->transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE);

    size_t ip_size = 0;

    if (family == NETHERNET_STUN_FAMILY_IPV4) {
        ip_size = 4;
    } else if (family == NETHERNET_STUN_FAMILY_IPV6) {
        ip_size = 16;
    }

    const uint8_t *ip = ip_size != 0 ? nethernet_byte_reader_bytes(&reader, ip_size) : NULL;

    if (ip == NULL || nethernet_byte_reader_remaining(&reader) != 0) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_address address = {.family = ip_size == 4 ? NETHERNET_ADDRESS_IPV4 : NETHERNET_ADDRESS_IPV6,
                                 .port = port};

    for (size_t index = 0; index < ip_size; index++) {
        address.ip[index] = (uint8_t)(ip[index] ^ mask[index]);
    }

    *out_address = address;

    return NETHERNET_STATUS_OK;
}

bool nethernet_stun_message_read_error_code(const nethernet_stun_message *message, uint16_t *out_code)
{
    const uint8_t *value = NULL;
    size_t size = 0;

    if (!nethernet_stun_message_find(message, NETHERNET_STUN_ATTRIBUTE_ERROR_CODE, &value, &size) || size < 4) {
        return false;
    }

    const unsigned error_class = value[2] & 0x07u;
    const unsigned number = value[3];

    if (error_class < 3 || error_class > 6 || number > 99) {
        return false;
    }

    *out_code = (uint16_t)((error_class * 100u) + number);

    return true;
}

bool nethernet_stun_message_check_integrity(const nethernet_stun_message *message, const nethernet_hmac_key *key)
{
    const size_t covered = message->integrity_offset;

    if (covered == 0) {
        return false;
    }

    /* The HMAC covers the header with its length set as if MESSAGE-INTEGRITY ended the message. */
    uint8_t copy[NETHERNET_STUN_MESSAGE_LIMIT];
    memcpy(copy, message->data, covered);
    const size_t length = covered - NETHERNET_STUN_HEADER_SIZE + STUN_ATTRIBUTE_HEADER_SIZE + STUN_INTEGRITY_SIZE;
    copy[2] = (uint8_t)(length >> 8);
    copy[3] = (uint8_t)length;

    return nethernet_hmac_key_verify(key, copy, covered, message->data + covered + STUN_ATTRIBUTE_HEADER_SIZE);
}
