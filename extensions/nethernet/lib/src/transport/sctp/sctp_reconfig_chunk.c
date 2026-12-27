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
 * @file sctp_reconfig_chunk.c
 * @brief RE-CONFIG chunk codec for stream resets.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_reconfig_chunk.h"

#include "core/encoding/byte_reader.h"
#include "transport/sctp/sctp_constants.h"

enum {
    incoming_reset = 14,
    ssn_tsn_reset = 15,
    add_outgoing_streams = 17,
    add_incoming_streams = 18,
    parameter_header_size = 4,
};

static nethernet_status reconfig_chunk_read_parameter(nethernet_sctp_reconfig_parameter *out, const uint16_t type,
                                                      const uint8_t *value, const size_t size)
{
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, value, size);
    *out = (nethernet_sctp_reconfig_parameter){0};

    switch (type) {
    case NETHERNET_SCTP_PARAMETER_OUTGOING_RESET:
        if (size < 12 || size % 2 != 0) {
            return NETHERNET_STATUS_MALFORMED;
        }

        out->kind = NETHERNET_SCTP_RECONFIG_OUTGOING_RESET;
        out->sequence = nethernet_byte_reader_u32be(&reader);
        nethernet_byte_reader_skip(&reader, 4);
        out->last_tsn = nethernet_byte_reader_u32be(&reader);
        out->streams = value + 12;
        out->stream_count = (size - 12) / 2;

        return NETHERNET_STATUS_OK;
    case NETHERNET_SCTP_PARAMETER_RECONFIG_RESPONSE:
        if (size < 8) {
            return NETHERNET_STATUS_MALFORMED;
        }

        out->kind = NETHERNET_SCTP_RECONFIG_RESPONSE;
        out->sequence = nethernet_byte_reader_u32be(&reader);
        out->result = nethernet_byte_reader_u32be(&reader);

        return NETHERNET_STATUS_OK;
    case incoming_reset:
    case ssn_tsn_reset:
    case add_outgoing_streams:
    case add_incoming_streams:
        if (size < 4) {
            return NETHERNET_STATUS_MALFORMED;
        }

        out->kind = NETHERNET_SCTP_RECONFIG_UNSUPPORTED_REQUEST;
        out->sequence = nethernet_byte_reader_u32be(&reader);

        return NETHERNET_STATUS_OK;
    default:
        return NETHERNET_STATUS_MALFORMED;
    }
}

nethernet_status nethernet_sctp_reconfig_chunk_parse(const nethernet_sctp_chunk *chunk,
                                                     nethernet_sctp_reconfig_parameter out[
    NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT], size_t *out_count)
{
    size_t offset = 0;
    *out_count = 0;

    while (offset < chunk->size) {
        const uint8_t *parameter = chunk->value + offset;
        const size_t remaining = chunk->size - offset;

        if (remaining < parameter_header_size || *out_count == NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT) {
            return NETHERNET_STATUS_MALFORMED;
        }

        const uint16_t type = (uint16_t)(((unsigned)parameter[0] << 8) | (unsigned)parameter[1]);
        const size_t length = ((unsigned)parameter[2] << 8) | (unsigned)parameter[3];

        if (length < parameter_header_size || length > remaining) {
            return NETHERNET_STATUS_MALFORMED;
        }

        const nethernet_status status = reconfig_chunk_read_parameter(
            &out[*out_count], type, parameter + parameter_header_size, length - parameter_header_size);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }

        ++*out_count;
        offset += (length + 3u) & ~(size_t)3u;
    }

    return *out_count == 0 ? NETHERNET_STATUS_MALFORMED : NETHERNET_STATUS_OK;
}

void nethernet_sctp_reconfig_chunk_write(nethernet_sctp_packet_writer *writer,
                                         const nethernet_sctp_reconfig_response *response,
                                         const nethernet_sctp_reset_request *request)
{
    nethernet_byte_writer *bytes = &writer->bytes;
    nethernet_sctp_packet_writer_begin_chunk(writer, NETHERNET_SCTP_CHUNK_RECONFIG, 0);

    if (request != NULL) {
        const size_t length = parameter_header_size + 12 + (2 * request->stream_count);
        nethernet_byte_writer_u16be(bytes, NETHERNET_SCTP_PARAMETER_OUTGOING_RESET);
        nethernet_byte_writer_u16be(bytes, (uint16_t)length);
        nethernet_byte_writer_u32be(bytes, request->sequence);
        nethernet_byte_writer_u32be(bytes, request->last_response);
        nethernet_byte_writer_u32be(bytes, request->last_tsn);

        for (size_t index = 0; index < request->stream_count; ++index) {
            nethernet_byte_writer_u16be(bytes, request->streams[index]);
        }

        nethernet_byte_writer_fill(bytes, 0, length % 4);
    }

    if (response != NULL) {
        nethernet_byte_writer_u16be(bytes, NETHERNET_SCTP_PARAMETER_RECONFIG_RESPONSE);
        nethernet_byte_writer_u16be(bytes, parameter_header_size + 8);
        nethernet_byte_writer_u32be(bytes, response->sequence);
        nethernet_byte_writer_u32be(bytes, response->result);
    }

    nethernet_sctp_packet_writer_end_chunk(writer);
}
