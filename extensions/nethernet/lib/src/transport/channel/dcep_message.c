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
 * @file dcep_message.c
 * @brief Data Channel Establishment Protocol messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/channel/dcep_message.h"

#include "core/encoding/byte_reader.h"
#include "core/encoding/byte_writer.h"

bool nethernet_dcep_channel_type_unordered(const uint8_t channel_type)
{
    return (channel_type & NETHERNET_DCEP_FLAG_UNORDERED) != 0;
}

bool nethernet_dcep_channel_type_known(const uint8_t channel_type)
{
    return (channel_type & ~NETHERNET_DCEP_FLAG_UNORDERED) <= NETHERNET_DCEP_PARTIAL_RELIABLE_TIMED;
}

nethernet_status nethernet_dcep_open_parse(const uint8_t *data, const size_t size, nethernet_dcep_open *out)
{
    if (size < NETHERNET_DCEP_OPEN_HEADER_SIZE || data[0] != NETHERNET_DCEP_MESSAGE_OPEN) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, data + 1, size - 1);
    out->channel_type = nethernet_byte_reader_u8(&reader);
    out->priority = nethernet_byte_reader_u16be(&reader);
    out->reliability = nethernet_byte_reader_u32be(&reader);
    out->label_size = nethernet_byte_reader_u16be(&reader);
    out->protocol_size = nethernet_byte_reader_u16be(&reader);

    if (!nethernet_dcep_channel_type_known(out->channel_type) ||
        size != NETHERNET_DCEP_OPEN_HEADER_SIZE + out->label_size + out->protocol_size) {
        return NETHERNET_STATUS_MALFORMED;
    }

    out->label = data + NETHERNET_DCEP_OPEN_HEADER_SIZE;
    out->protocol = out->label + out->label_size;

    return NETHERNET_STATUS_OK;
}

size_t nethernet_dcep_open_write(const nethernet_dcep_open *open, uint8_t *out, const size_t capacity)
{
    if (open->label_size > UINT16_MAX || open->protocol_size > UINT16_MAX) {
        return 0;
    }

    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, out, capacity);
    nethernet_byte_writer_u8(&writer, NETHERNET_DCEP_MESSAGE_OPEN);
    nethernet_byte_writer_u8(&writer, open->channel_type);
    nethernet_byte_writer_u16be(&writer, open->priority);
    nethernet_byte_writer_u32be(&writer, open->reliability);
    nethernet_byte_writer_u16be(&writer, (uint16_t)open->label_size);
    nethernet_byte_writer_u16be(&writer, (uint16_t)open->protocol_size);

    if (open->label_size > 0) {
        nethernet_byte_writer_bytes(&writer, open->label, open->label_size);
    }

    if (open->protocol_size > 0) {
        nethernet_byte_writer_bytes(&writer, open->protocol, open->protocol_size);
    }

    return nethernet_byte_writer_failed(&writer) ? 0 : nethernet_byte_writer_size(&writer);
}
