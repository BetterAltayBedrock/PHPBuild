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
 * @file lan_packet.c
 * @brief Plain payload of LAN datagrams: discovery request, discovery response and addressed message.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/lan/lan_packet.h"

#include <string.h>

#include "core/encoding/byte_reader.h"
#include "core/encoding/byte_writer.h"

enum { lan_message_prefix = NETHERNET_LAN_PACKET_HEADER_SIZE + 12 };

static size_t lan_body_size(const nethernet_lan_packet *packet)
{
    switch (packet->kind) {
    case NETHERNET_LAN_PACKET_REQUEST:
        return 0;
    case NETHERNET_LAN_PACKET_RESPONSE:
        return 4 + (2 * packet->data_size);
    case NETHERNET_LAN_PACKET_MESSAGE:
        return 12 + packet->data_size;
    }

    return 0;
}

/* Messages report the header plus a capped data length; the other packets report their whole size. */
static uint16_t lan_declared_length(const nethernet_lan_packet *packet, const size_t total)
{
    if (packet->kind != NETHERNET_LAN_PACKET_MESSAGE) {
        return (uint16_t)total;
    }

    const size_t data =
        packet->data_size < NETHERNET_LAN_MESSAGE_DECLARED_MAX ? packet->data_size : NETHERNET_LAN_MESSAGE_DECLARED_MAX;

    return (uint16_t)(lan_message_prefix + data);
}

nethernet_status nethernet_lan_packet_write(const nethernet_lan_packet *packet, uint8_t *out, const size_t capacity,
                                            size_t *out_size)
{
    static const char digits[] = "0123456789abcdef";

    if (packet->kind > NETHERNET_LAN_PACKET_MESSAGE || (packet->data == NULL && packet->data_size > 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const size_t total = NETHERNET_LAN_PACKET_HEADER_SIZE + lan_body_size(packet);
    *out_size = total;

    if (total > UINT16_MAX) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (out == NULL || capacity < total) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, out, capacity);
    nethernet_byte_writer_u16le(&writer, lan_declared_length(packet, total));
    nethernet_byte_writer_u16le(&writer, (uint16_t)packet->kind);
    nethernet_byte_writer_u64le(&writer, packet->sender_id);
    nethernet_byte_writer_u64le(&writer, 0);

    if (packet->kind == NETHERNET_LAN_PACKET_RESPONSE) {
        nethernet_byte_writer_u32le(&writer, (uint32_t)(2 * packet->data_size));

        for (size_t index = 0; index < packet->data_size; ++index) {
            const uint8_t pair[2] = {
                (uint8_t)digits[packet->data[index] >> 4],
                (uint8_t)digits[packet->data[index] & 15],
            };
            nethernet_byte_writer_bytes(&writer, pair, 2);
        }
    } else if (packet->kind == NETHERNET_LAN_PACKET_MESSAGE) {
        const size_t declared = packet->data_size < NETHERNET_LAN_MESSAGE_DECLARED_MAX
                                    ? packet->data_size
                                    : NETHERNET_LAN_MESSAGE_DECLARED_MAX;
        nethernet_byte_writer_u64le(&writer, packet->recipient_id);
        nethernet_byte_writer_u32le(&writer, (uint32_t)declared);
        nethernet_byte_writer_bytes(&writer, packet->data, packet->data_size);
    }

    return NETHERNET_STATUS_OK;
}

static int lan_hex_value(const uint8_t character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }

    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }

    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }

    return -1;
}

static nethernet_status lan_read_response(nethernet_byte_reader *reader, uint8_t *scratch, const size_t capacity,
                                          nethernet_lan_packet *out)
{
    (void)nethernet_byte_reader_u32le(reader);
    const size_t remaining = nethernet_byte_reader_remaining(reader);
    const uint8_t *text = nethernet_byte_reader_bytes(reader, remaining);

    if (nethernet_byte_reader_failed(reader) || remaining % 2 != 0 || remaining / 2 > capacity) {
        return NETHERNET_STATUS_MALFORMED;
    }

    for (size_t index = 0; index < remaining / 2; ++index) {
        const int high = lan_hex_value(text[2 * index]);
        const int low = lan_hex_value(text[(2 * index) + 1]);

        if (high < 0 || low < 0) {
            return NETHERNET_STATUS_MALFORMED;
        }

        scratch[index] = (uint8_t)(((unsigned)high << 4) | (unsigned)low);
    }

    out->data = scratch;
    out->data_size = remaining / 2;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_lan_packet_read(const uint8_t *payload, const size_t size, uint8_t *scratch,
                                           const size_t scratch_capacity, nethernet_lan_packet *out)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, payload, size);
    memset(out, 0, sizeof(*out));
    const uint16_t declared = nethernet_byte_reader_u16le(&reader);
    const uint16_t kind = nethernet_byte_reader_u16le(&reader);
    out->sender_id = nethernet_byte_reader_u64le(&reader);
    nethernet_byte_reader_skip(&reader, 8);

    if (nethernet_byte_reader_failed(&reader) || declared > size || kind > NETHERNET_LAN_PACKET_MESSAGE) {
        return NETHERNET_STATUS_MALFORMED;
    }

    out->kind = (nethernet_lan_packet_kind)kind;

    if (out->kind == NETHERNET_LAN_PACKET_RESPONSE) {
        return lan_read_response(&reader, scratch, scratch_capacity, out);
    }

    if (out->kind == NETHERNET_LAN_PACKET_MESSAGE) {
        out->recipient_id = nethernet_byte_reader_u64le(&reader);
        (void)nethernet_byte_reader_u32le(&reader);
        out->data_size = nethernet_byte_reader_remaining(&reader);
        out->data = nethernet_byte_reader_bytes(&reader, out->data_size);

        if (nethernet_byte_reader_failed(&reader)) {
            return NETHERNET_STATUS_MALFORMED;
        }
    }

    return NETHERNET_STATUS_OK;
}
