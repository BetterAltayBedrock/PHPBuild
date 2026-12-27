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
 * @file sctp_packet_writer.c
 * @brief Builder of outgoing SCTP packets.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_packet_writer.h"

#include "core/encoding/crc32c.h"
#include "transport/sctp/sctp_constants.h"

void nethernet_sctp_packet_writer_begin(nethernet_sctp_packet_writer *writer, uint8_t *buffer,
                                        const uint32_t verification_tag)
{
    nethernet_byte_writer_init(&writer->bytes, buffer, NETHERNET_SCTP_PACKET_LIMIT);
    nethernet_byte_writer_u16be(&writer->bytes, NETHERNET_SCTP_PORT);
    nethernet_byte_writer_u16be(&writer->bytes, NETHERNET_SCTP_PORT);
    nethernet_byte_writer_u32be(&writer->bytes, verification_tag);
    nethernet_byte_writer_u32be(&writer->bytes, 0);
    writer->chunk_start = 0;
}

size_t nethernet_sctp_packet_writer_room(const nethernet_sctp_packet_writer *writer)
{
    return nethernet_byte_writer_remaining(&writer->bytes);
}

void nethernet_sctp_packet_writer_begin_chunk(nethernet_sctp_packet_writer *writer, const uint8_t type,
                                              const uint8_t flags)
{
    writer->chunk_start = nethernet_byte_writer_size(&writer->bytes);
    nethernet_byte_writer_u8(&writer->bytes, type);
    nethernet_byte_writer_u8(&writer->bytes, flags);
    nethernet_byte_writer_u16be(&writer->bytes, 0);
}

void nethernet_sctp_packet_writer_end_chunk(nethernet_sctp_packet_writer *writer)
{
    if (nethernet_byte_writer_failed(&writer->bytes)) {
        return;
    }

    const size_t length = nethernet_byte_writer_size(&writer->bytes) - writer->chunk_start;
    writer->bytes.data[writer->chunk_start + 2] = (uint8_t)(length >> 8);
    writer->bytes.data[writer->chunk_start + 3] = (uint8_t)length;
    nethernet_byte_writer_fill(&writer->bytes, 0, (4u - (length % 4u)) % 4u);
}

bool nethernet_sctp_packet_writer_has_chunks(const nethernet_sctp_packet_writer *writer)
{
    return nethernet_byte_writer_size(&writer->bytes) > NETHERNET_SCTP_COMMON_HEADER_SIZE;
}

size_t nethernet_sctp_packet_writer_finish(nethernet_sctp_packet_writer *writer)
{
    if (nethernet_byte_writer_failed(&writer->bytes)) {
        return 0;
    }

    const size_t size = nethernet_byte_writer_size(&writer->bytes);
    const uint32_t checksum = nethernet_crc32c_compute(writer->bytes.data, size);
    writer->bytes.data[8] = (uint8_t)checksum;
    writer->bytes.data[9] = (uint8_t)(checksum >> 8);
    writer->bytes.data[10] = (uint8_t)(checksum >> 16);
    writer->bytes.data[11] = (uint8_t)(checksum >> 24);

    return size;
}
