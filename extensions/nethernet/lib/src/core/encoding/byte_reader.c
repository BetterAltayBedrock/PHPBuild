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
 * @file byte_reader.c
 * @brief Bounds-checked reader over a byte range.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/byte_reader.h"

static const uint8_t *byte_reader_take(nethernet_byte_reader *reader, const size_t size)
{
    if (reader->failed || size > reader->size - reader->offset) {
        reader->failed = true;

        return NULL;
    }

    const uint8_t *view = reader->data + reader->offset;
    reader->offset += size;

    return view;
}

void nethernet_byte_reader_init(nethernet_byte_reader *reader, const void *data, const size_t size)
{
    static const uint8_t empty_range[1] = {0};

    reader->data = data != NULL ? data : empty_range;
    reader->size = data != NULL ? size : 0;
    reader->offset = 0;
    reader->failed = false;
}

uint8_t nethernet_byte_reader_u8(nethernet_byte_reader *reader)
{
    const uint8_t *bytes = byte_reader_take(reader, 1);

    return bytes != NULL ? bytes[0] : 0;
}

uint16_t nethernet_byte_reader_u16be(nethernet_byte_reader *reader)
{
    const uint8_t *bytes = byte_reader_take(reader, 2);

    if (bytes == NULL) {
        return 0;
    }

    return (uint16_t)((uint16_t)(bytes[0] << 8) | bytes[1]);
}

uint32_t nethernet_byte_reader_u32be(nethernet_byte_reader *reader)
{
    const uint8_t *bytes = byte_reader_take(reader, 4);

    if (bytes == NULL) {
        return 0;
    }

    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | bytes[3];
}

uint64_t nethernet_byte_reader_u64be(nethernet_byte_reader *reader)
{
    const uint64_t high = nethernet_byte_reader_u32be(reader);
    const uint64_t low = nethernet_byte_reader_u32be(reader);

    return reader->failed ? 0 : (high << 32) | low;
}

uint16_t nethernet_byte_reader_u16le(nethernet_byte_reader *reader)
{
    const uint8_t *bytes = byte_reader_take(reader, 2);

    if (bytes == NULL) {
        return 0;
    }

    return (uint16_t)((uint16_t)(bytes[1] << 8) | bytes[0]);
}

uint32_t nethernet_byte_reader_u32le(nethernet_byte_reader *reader)
{
    const uint8_t *bytes = byte_reader_take(reader, 4);

    if (bytes == NULL) {
        return 0;
    }

    return ((uint32_t)bytes[3] << 24) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[1] << 8) | bytes[0];
}

uint64_t nethernet_byte_reader_u64le(nethernet_byte_reader *reader)
{
    const uint64_t low = nethernet_byte_reader_u32le(reader);
    const uint64_t high = nethernet_byte_reader_u32le(reader);

    return reader->failed ? 0 : (high << 32) | low;
}

const uint8_t *nethernet_byte_reader_bytes(nethernet_byte_reader *reader, const size_t size)
{
    return byte_reader_take(reader, size);
}

void nethernet_byte_reader_skip(nethernet_byte_reader *reader, const size_t size)
{
    (void)byte_reader_take(reader, size);
}

size_t nethernet_byte_reader_remaining(const nethernet_byte_reader *reader)
{
    return reader->failed ? 0 : reader->size - reader->offset;
}

bool nethernet_byte_reader_failed(const nethernet_byte_reader *reader)
{
    return reader->failed;
}
