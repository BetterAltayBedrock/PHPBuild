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
 * @file stun_writer.c
 * @brief Builder of outgoing STUN messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/ice/stun_writer.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/encoding/crc32.h"

#define STUN_WRITER_ATTRIBUTE_HEADER_SIZE 4u

/* Sets the header length as if the message ended after @p trailing more bytes. */
static void stun_writer_set_length(nethernet_stun_writer *writer, const size_t trailing)
{
    const size_t length = nethernet_byte_writer_size(&writer->bytes) - NETHERNET_STUN_HEADER_SIZE + trailing;
    writer->bytes.data[2] = (uint8_t)(length >> 8);
    writer->bytes.data[3] = (uint8_t)length;
}

void nethernet_stun_writer_begin(nethernet_stun_writer *writer, uint8_t *buffer, const size_t capacity,
                                 const uint16_t type, const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE])
{
    nethernet_byte_writer_init(&writer->bytes, buffer, capacity);
    memcpy(writer->transaction_id, transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE);
    nethernet_byte_writer_u16be(&writer->bytes, type);
    nethernet_byte_writer_u16be(&writer->bytes, 0);
    nethernet_byte_writer_u32be(&writer->bytes, NETHERNET_STUN_MAGIC_COOKIE);
    nethernet_byte_writer_bytes(&writer->bytes, transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE);
}

void nethernet_stun_writer_add(nethernet_stun_writer *writer, const uint16_t attribute, const void *value,
                               const size_t size)
{
    if (size > UINT16_MAX) {
        writer->bytes.failed = true;

        return;
    }

    nethernet_byte_writer_u16be(&writer->bytes, attribute);
    nethernet_byte_writer_u16be(&writer->bytes, (uint16_t)size);
    nethernet_byte_writer_bytes(&writer->bytes, value, size);
    nethernet_byte_writer_fill(&writer->bytes, 0, (4u - (size % 4u)) % 4u);
}

void nethernet_stun_writer_add_u32(nethernet_stun_writer *writer, const uint16_t attribute, const uint32_t value)
{
    nethernet_byte_writer_u16be(&writer->bytes, attribute);
    nethernet_byte_writer_u16be(&writer->bytes, 4);
    nethernet_byte_writer_u32be(&writer->bytes, value);
}

void nethernet_stun_writer_add_u64(nethernet_stun_writer *writer, const uint16_t attribute, const uint64_t value)
{
    nethernet_byte_writer_u16be(&writer->bytes, attribute);
    nethernet_byte_writer_u16be(&writer->bytes, 8);
    nethernet_byte_writer_u64be(&writer->bytes, value);
}

void nethernet_stun_writer_add_xor_address(nethernet_stun_writer *writer, const uint16_t attribute,
                                           const nethernet_address *address)
{
    const bool ipv4 = address->family == NETHERNET_ADDRESS_IPV4;
    const size_t ip_size = ipv4 ? 4u : 16u;
    uint8_t mask[16] = {NETHERNET_STUN_MAGIC_COOKIE_BYTES};
    memcpy(mask + 4, writer->transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE);

    nethernet_byte_writer_u16be(&writer->bytes, attribute);
    nethernet_byte_writer_u16be(&writer->bytes, (uint16_t)(4u + ip_size));
    nethernet_byte_writer_u8(&writer->bytes, 0);
    nethernet_byte_writer_u8(&writer->bytes, ipv4 ? NETHERNET_STUN_FAMILY_IPV4 : NETHERNET_STUN_FAMILY_IPV6);
    nethernet_byte_writer_u16be(&writer->bytes, (uint16_t)(address->port ^ (NETHERNET_STUN_MAGIC_COOKIE >> 16)));

    for (size_t index = 0; index < ip_size; index++) {
        nethernet_byte_writer_u8(&writer->bytes, (uint8_t)(address->ip[index] ^ mask[index]));
    }
}

void nethernet_stun_writer_add_error_code(nethernet_stun_writer *writer, const uint16_t code, const char *reason)
{
    const size_t reason_size = nethernet_bounded_length(reason, NETHERNET_TEXT_LIMIT);
    const size_t size = 4u + reason_size;

    nethernet_byte_writer_u16be(&writer->bytes, NETHERNET_STUN_ATTRIBUTE_ERROR_CODE);
    nethernet_byte_writer_u16be(&writer->bytes, (uint16_t)size);
    nethernet_byte_writer_u16be(&writer->bytes, 0);
    nethernet_byte_writer_u8(&writer->bytes, (uint8_t)(code / 100u));
    nethernet_byte_writer_u8(&writer->bytes, (uint8_t)(code % 100u));
    nethernet_byte_writer_bytes(&writer->bytes, reason, reason_size);
    nethernet_byte_writer_fill(&writer->bytes, 0, (4u - (size % 4u)) % 4u);
}

nethernet_status nethernet_stun_writer_add_integrity(nethernet_stun_writer *writer, const nethernet_hmac_key *key)
{
    if (nethernet_byte_writer_failed(&writer->bytes)) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    uint8_t mac[NETHERNET_SHA1_SIZE];
    stun_writer_set_length(writer, STUN_WRITER_ATTRIBUTE_HEADER_SIZE + NETHERNET_SHA1_SIZE);
    const nethernet_status status =
        nethernet_hmac_key_compute(key, writer->bytes.data, nethernet_byte_writer_size(&writer->bytes), mac);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_stun_writer_add(writer, NETHERNET_STUN_ATTRIBUTE_MESSAGE_INTEGRITY, mac, sizeof(mac));

    return nethernet_byte_writer_failed(&writer->bytes) ? NETHERNET_STATUS_BUFFER_TOO_SMALL : NETHERNET_STATUS_OK;
}

nethernet_status nethernet_stun_writer_finish(nethernet_stun_writer *writer, const bool fingerprint, size_t *out_size)
{
    if (nethernet_byte_writer_failed(&writer->bytes)) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    if (fingerprint) {
        stun_writer_set_length(writer, STUN_WRITER_ATTRIBUTE_HEADER_SIZE + 4u);
        const uint32_t checksum =
            nethernet_crc32_compute(writer->bytes.data, nethernet_byte_writer_size(&writer->bytes)) ^
            NETHERNET_STUN_FINGERPRINT_XOR;
        nethernet_stun_writer_add_u32(writer, NETHERNET_STUN_ATTRIBUTE_FINGERPRINT, checksum);

        if (nethernet_byte_writer_failed(&writer->bytes)) {
            return NETHERNET_STATUS_BUFFER_TOO_SMALL;
        }
    }

    stun_writer_set_length(writer, 0);
    *out_size = nethernet_byte_writer_size(&writer->bytes);

    return NETHERNET_STATUS_OK;
}
