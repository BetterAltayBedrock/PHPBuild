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
 * @file sctp_packet_reader.c
 * @brief Validation of received SCTP packets and iteration over their chunks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_packet_reader.h"

#include "core/encoding/byte_reader.h"
#include "core/encoding/crc32c.h"
#include "transport/sctp/sctp_constants.h"

#define SCTP_CHECKSUM_OFFSET 8u
#define SCTP_CHECKSUM_SIZE   4u

static uint32_t sctp_packet_reader_checksum(const uint8_t *data, const size_t size)
{
    /* The checksum covers the packet with its own field read as zero; it is stored little-endian. */
    static const uint8_t zero_field[SCTP_CHECKSUM_SIZE] = {0, 0, 0, 0};
    const size_t rest = SCTP_CHECKSUM_OFFSET + SCTP_CHECKSUM_SIZE;
    uint32_t state = nethernet_crc32c_update(NETHERNET_CRC32C_INITIAL, data, SCTP_CHECKSUM_OFFSET);

    state = nethernet_crc32c_update(state, zero_field, sizeof(zero_field));
    state = nethernet_crc32c_update(state, data + rest, size - rest);

    return nethernet_crc32c_finish(state);
}

nethernet_status nethernet_sctp_packet_reader_open(nethernet_sctp_packet_reader *reader, const uint8_t *data,
                                                   const size_t size)
{
    if (data == NULL || size < NETHERNET_SCTP_COMMON_HEADER_SIZE || size > NETHERNET_SCTP_RECEIVE_PACKET_LIMIT ||
        size % 4 != 0) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_byte_reader header;
    nethernet_byte_reader_init(&header, data, NETHERNET_SCTP_COMMON_HEADER_SIZE);
    reader->data = data;
    reader->size = size;
    reader->offset = NETHERNET_SCTP_COMMON_HEADER_SIZE;
    reader->source_port = nethernet_byte_reader_u16be(&header);
    reader->destination_port = nethernet_byte_reader_u16be(&header);
    reader->verification_tag = nethernet_byte_reader_u32be(&header);
    const uint32_t checksum = nethernet_byte_reader_u32le(&header);

    if (checksum != sctp_packet_reader_checksum(data, size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_sctp_packet_reader_next(nethernet_sctp_packet_reader *reader,
                                                   nethernet_sctp_chunk *out_chunk)
{
    const size_t remaining = reader->size - reader->offset;

    if (remaining == 0) {
        return NETHERNET_STATUS_CLOSED;
    }

    if (remaining < NETHERNET_SCTP_CHUNK_HEADER_SIZE) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const uint8_t *chunk = reader->data + reader->offset;
    const size_t length = ((unsigned)chunk[2] << 8) | (unsigned)chunk[3];
    const size_t padded = (length + 3u) & ~(size_t)3u;

    if (length < NETHERNET_SCTP_CHUNK_HEADER_SIZE || padded > remaining) {
        return NETHERNET_STATUS_MALFORMED;
    }

    *out_chunk = (nethernet_sctp_chunk){
        .type = chunk[0],
        .flags = chunk[1],
        .value = chunk + NETHERNET_SCTP_CHUNK_HEADER_SIZE,
        .size = length - NETHERNET_SCTP_CHUNK_HEADER_SIZE,
    };
    reader->offset += padded;

    return NETHERNET_STATUS_OK;
}
