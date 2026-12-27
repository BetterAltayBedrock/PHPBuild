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
 * @file sctp_data_chunk.c
 * @brief DATA chunk codec.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_data_chunk.h"

#include "core/encoding/byte_reader.h"
#include "transport/sctp/sctp_constants.h"

nethernet_status nethernet_sctp_data_chunk_parse(nethernet_sctp_data_chunk *out, const nethernet_sctp_chunk *chunk)
{
    enum { fixed_size = 12 };

    if (chunk->size <= fixed_size) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, chunk->value, chunk->size);
    out->flags = chunk->flags;
    out->tsn = nethernet_byte_reader_u32be(&reader);
    out->stream = nethernet_byte_reader_u16be(&reader);
    out->ssn = nethernet_byte_reader_u16be(&reader);
    out->ppid = nethernet_byte_reader_u32be(&reader);
    out->data = chunk->value + fixed_size;
    out->size = chunk->size - fixed_size;

    return NETHERNET_STATUS_OK;
}

void nethernet_sctp_data_chunk_write(nethernet_sctp_packet_writer *writer, const nethernet_sctp_data_chunk *data)
{
    nethernet_sctp_packet_writer_begin_chunk(writer, NETHERNET_SCTP_CHUNK_DATA, data->flags);
    nethernet_byte_writer_u32be(&writer->bytes, data->tsn);
    nethernet_byte_writer_u16be(&writer->bytes, data->stream);
    nethernet_byte_writer_u16be(&writer->bytes, data->ssn);
    nethernet_byte_writer_u32be(&writer->bytes, data->ppid);
    nethernet_byte_writer_bytes(&writer->bytes, data->data, data->size);
    nethernet_sctp_packet_writer_end_chunk(writer);
}
