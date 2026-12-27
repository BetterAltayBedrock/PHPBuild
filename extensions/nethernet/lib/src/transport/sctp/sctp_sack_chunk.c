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
 * @file sctp_sack_chunk.c
 * @brief SACK chunk codec.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_sack_chunk.h"

#include "core/encoding/byte_reader.h"
#include "transport/sctp/sctp_constants.h"

nethernet_status nethernet_sctp_sack_chunk_parse(nethernet_sctp_sack_chunk *out, const nethernet_sctp_chunk *chunk)
{
    enum { fixed_size = 12 };

    if (chunk->size < fixed_size) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, chunk->value, chunk->size);
    out->cumulative_tsn = nethernet_byte_reader_u32be(&reader);
    out->receive_window = nethernet_byte_reader_u32be(&reader);
    const size_t gaps = nethernet_byte_reader_u16be(&reader);
    const size_t duplicates = nethernet_byte_reader_u16be(&reader);

    if (chunk->size != fixed_size + (4u * (gaps + duplicates))) {
        return NETHERNET_STATUS_MALFORMED;
    }

    out->gap_count = 0;

    for (size_t index = 0; index < gaps; ++index) {
        const uint16_t start = nethernet_byte_reader_u16be(&reader);
        const uint16_t end = nethernet_byte_reader_u16be(&reader);

        if (start == 0 || end < start) {
            return NETHERNET_STATUS_MALFORMED;
        }

        if (out->gap_count < NETHERNET_SCTP_GAP_BLOCK_LIMIT) {
            out->gaps[out->gap_count++] = (nethernet_sctp_gap_block){.start = start, .end = end};
        }
    }

    out->duplicate_count = 0;

    for (size_t index = 0; index < duplicates; ++index) {
        const uint32_t tsn = nethernet_byte_reader_u32be(&reader);

        if (out->duplicate_count < NETHERNET_SCTP_DUPLICATE_LIMIT) {
            out->duplicates[out->duplicate_count++] = tsn;
        }
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_sctp_sack_chunk_write(nethernet_sctp_packet_writer *writer, const nethernet_sctp_sack_chunk *sack)
{
    nethernet_sctp_packet_writer_begin_chunk(writer, NETHERNET_SCTP_CHUNK_SACK, 0);
    nethernet_byte_writer_u32be(&writer->bytes, sack->cumulative_tsn);
    nethernet_byte_writer_u32be(&writer->bytes, sack->receive_window);
    nethernet_byte_writer_u16be(&writer->bytes, (uint16_t)sack->gap_count);
    nethernet_byte_writer_u16be(&writer->bytes, (uint16_t)sack->duplicate_count);

    for (size_t index = 0; index < sack->gap_count; ++index) {
        nethernet_byte_writer_u16be(&writer->bytes, sack->gaps[index].start);
        nethernet_byte_writer_u16be(&writer->bytes, sack->gaps[index].end);
    }

    for (size_t index = 0; index < sack->duplicate_count; ++index) {
        nethernet_byte_writer_u32be(&writer->bytes, sack->duplicates[index]);
    }

    nethernet_sctp_packet_writer_end_chunk(writer);
}
