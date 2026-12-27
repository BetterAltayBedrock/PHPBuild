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
 * @file sctp_init_chunk.c
 * @brief INIT and INIT ACK chunk codec.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_init_chunk.h"

#include <string.h>

#include "core/encoding/byte_reader.h"
#include "transport/sctp/sctp_constants.h"

enum { init_fixed_size = 16, parameter_header_size = 4, unrecognized_parameter = 8 };

static void init_chunk_read_extensions(nethernet_sctp_init_chunk *out, const uint8_t *types, const size_t count)
{
    for (size_t index = 0; index < count; ++index) {
        if (types[index] == NETHERNET_SCTP_CHUNK_FORWARD_TSN) {
            out->forward_tsn_supported = true;
        } else if (types[index] == NETHERNET_SCTP_CHUNK_RECONFIG) {
            out->reconfig_supported = true;
        }
    }
}

static bool init_chunk_read_parameter(nethernet_sctp_init_chunk *out, const uint16_t type, const uint8_t *parameter,
                                      const size_t length)
{
    const uint8_t *value = parameter + parameter_header_size;
    const size_t size = length - parameter_header_size;

    switch (type) {
    case NETHERNET_SCTP_PARAMETER_STATE_COOKIE:
        out->cookie = value;
        out->cookie_size = size;

        return true;
    case NETHERNET_SCTP_PARAMETER_SUPPORTED_EXTENSIONS:
        init_chunk_read_extensions(out, value, size);

        return true;
    case NETHERNET_SCTP_PARAMETER_FORWARD_TSN_SUPPORTED:
        out->forward_tsn_supported = true;

        return true;
    default:
        break;
    }

    /* The two high bits of an unknown type say whether to report it and whether to keep reading. */
    if ((type & NETHERNET_SCTP_PARAMETER_UNKNOWN_REPORT) != 0 &&
        out->unrecognized_count < NETHERNET_SCTP_UNRECOGNIZED_PARAMETER_LIMIT) {
        out->unrecognized[out->unrecognized_count++] =
            (nethernet_sctp_unrecognized_parameter){.data = parameter, .size = length};
    }

    return (type & NETHERNET_SCTP_PARAMETER_UNKNOWN_SKIP) != 0;
}

nethernet_status nethernet_sctp_init_chunk_parse(nethernet_sctp_init_chunk *out, const nethernet_sctp_chunk *chunk)
{
    if (chunk->size < init_fixed_size) {
        return NETHERNET_STATUS_MALFORMED;
    }

    memset(out, 0, sizeof(*out));
    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, chunk->value, chunk->size);
    out->initiate_tag = nethernet_byte_reader_u32be(&reader);
    out->receive_window = nethernet_byte_reader_u32be(&reader);
    out->outbound_streams = nethernet_byte_reader_u16be(&reader);
    out->inbound_streams = nethernet_byte_reader_u16be(&reader);
    out->initial_tsn = nethernet_byte_reader_u32be(&reader);

    if (out->initiate_tag == 0 || out->outbound_streams == 0 || out->inbound_streams == 0) {
        return NETHERNET_STATUS_MALFORMED;
    }

    size_t offset = init_fixed_size;
    bool proceed = true;

    while (proceed && offset <= chunk->size && chunk->size - offset >= parameter_header_size) {
        const uint8_t *parameter = chunk->value + offset;
        const uint16_t type = (uint16_t)(((unsigned)parameter[0] << 8) | (unsigned)parameter[1]);
        const size_t length = ((unsigned)parameter[2] << 8) | (unsigned)parameter[3];

        if (length < parameter_header_size || length > chunk->size - offset) {
            return NETHERNET_STATUS_MALFORMED;
        }

        proceed = init_chunk_read_parameter(out, type, parameter, length);
        offset += (length + 3u) & ~(size_t)3u;
    }

    return NETHERNET_STATUS_OK;
}

static void init_chunk_write_parameter(nethernet_sctp_packet_writer *writer, const uint16_t type, const void *value,
                                       const size_t size)
{
    nethernet_byte_writer_u16be(&writer->bytes, type);
    nethernet_byte_writer_u16be(&writer->bytes, (uint16_t)(parameter_header_size + size));
    nethernet_byte_writer_bytes(&writer->bytes, value, size);
    nethernet_byte_writer_fill(&writer->bytes, 0, (4u - (size % 4u)) % 4u);
}

void nethernet_sctp_init_chunk_write(nethernet_sctp_packet_writer *writer, const uint8_t type,
                                     const nethernet_sctp_init_chunk *init)
{
    static const uint8_t extensions[] = {NETHERNET_SCTP_CHUNK_FORWARD_TSN, NETHERNET_SCTP_CHUNK_RECONFIG};
    nethernet_sctp_packet_writer_begin_chunk(writer, type, 0);
    nethernet_byte_writer_u32be(&writer->bytes, init->initiate_tag);
    nethernet_byte_writer_u32be(&writer->bytes, init->receive_window);
    nethernet_byte_writer_u16be(&writer->bytes, init->outbound_streams);
    nethernet_byte_writer_u16be(&writer->bytes, init->inbound_streams);
    nethernet_byte_writer_u32be(&writer->bytes, init->initial_tsn);
    init_chunk_write_parameter(writer, NETHERNET_SCTP_PARAMETER_SUPPORTED_EXTENSIONS, extensions, sizeof(extensions));
    init_chunk_write_parameter(writer, NETHERNET_SCTP_PARAMETER_FORWARD_TSN_SUPPORTED, NULL, 0);

    if (init->cookie != NULL) {
        init_chunk_write_parameter(writer, NETHERNET_SCTP_PARAMETER_STATE_COOKIE, init->cookie, init->cookie_size);
    }

    for (size_t index = 0; index < init->unrecognized_count; ++index) {
        const nethernet_sctp_unrecognized_parameter *parameter = &init->unrecognized[index];
        init_chunk_write_parameter(writer, unrecognized_parameter, parameter->data, parameter->size);
    }

    nethernet_sctp_packet_writer_end_chunk(writer);
}
