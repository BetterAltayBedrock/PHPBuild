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
 * @file sctp_forward_tsn_chunk.c
 * @brief FORWARD TSN chunk codec.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_forward_tsn_chunk.h"

#include "core/encoding/byte_reader.h"

nethernet_status nethernet_sctp_forward_tsn_chunk_parse(nethernet_sctp_forward_tsn_chunk *out,
                                                        const nethernet_sctp_chunk *chunk)
{
    if (chunk->size < 4 || chunk->size % 4 != 0 || (chunk->size - 4) / 4 > NETHERNET_SCTP_FORWARD_TSN_STREAM_LIMIT) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, chunk->value, chunk->size);
    out->new_cumulative_tsn = nethernet_byte_reader_u32be(&reader);
    out->stream_count = (chunk->size - 4) / 4;

    for (size_t index = 0; index < out->stream_count; ++index) {
        out->streams[index].stream = nethernet_byte_reader_u16be(&reader);
        out->streams[index].ssn = nethernet_byte_reader_u16be(&reader);
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_sctp_forward_tsn_chunk_write(nethernet_sctp_packet_writer *writer,
                                            const nethernet_sctp_forward_tsn_chunk *forward)
{
    nethernet_sctp_packet_writer_begin_chunk(writer, NETHERNET_SCTP_CHUNK_FORWARD_TSN, 0);
    nethernet_byte_writer_u32be(&writer->bytes, forward->new_cumulative_tsn);

    for (size_t index = 0; index < forward->stream_count; ++index) {
        nethernet_byte_writer_u16be(&writer->bytes, forward->streams[index].stream);
        nethernet_byte_writer_u16be(&writer->bytes, forward->streams[index].ssn);
    }

    nethernet_sctp_packet_writer_end_chunk(writer);
}
