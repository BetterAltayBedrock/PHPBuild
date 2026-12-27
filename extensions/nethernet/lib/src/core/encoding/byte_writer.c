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
 * @file byte_writer.c
 * @brief Bounds-checked writer into a fixed buffer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/byte_writer.h"

#include <string.h>

static uint8_t *byte_writer_take(nethernet_byte_writer *writer, const size_t size)
{
    if (writer->failed || size > writer->capacity - writer->size) {
        writer->failed = true;

        return NULL;
    }

    uint8_t *slot = writer->data + writer->size;
    writer->size += size;

    return slot;
}

void nethernet_byte_writer_init(nethernet_byte_writer *writer, void *data, const size_t capacity)
{
    writer->data = data;
    writer->capacity = data != NULL ? capacity : 0;
    writer->size = 0;
    writer->failed = false;
}

void nethernet_byte_writer_u8(nethernet_byte_writer *writer, const uint8_t value)
{
    uint8_t *slot = byte_writer_take(writer, 1);

    if (slot != NULL) {
        slot[0] = value;
    }
}

void nethernet_byte_writer_u16be(nethernet_byte_writer *writer, const uint16_t value)
{
    uint8_t *slot = byte_writer_take(writer, 2);

    if (slot != NULL) {
        slot[0] = (uint8_t)(value >> 8);
        slot[1] = (uint8_t)value;
    }
}

void nethernet_byte_writer_u32be(nethernet_byte_writer *writer, const uint32_t value)
{
    uint8_t *slot = byte_writer_take(writer, 4);

    if (slot != NULL) {
        slot[0] = (uint8_t)(value >> 24);
        slot[1] = (uint8_t)(value >> 16);
        slot[2] = (uint8_t)(value >> 8);
        slot[3] = (uint8_t)value;
    }
}

void nethernet_byte_writer_u64be(nethernet_byte_writer *writer, const uint64_t value)
{
    uint8_t *slot = byte_writer_take(writer, 8);

    if (slot != NULL) {
        for (unsigned index = 0; index < 8; index++) {
            slot[index] = (uint8_t)(value >> (56u - (8u * index)));
        }
    }
}

void nethernet_byte_writer_u16le(nethernet_byte_writer *writer, const uint16_t value)
{
    uint8_t *slot = byte_writer_take(writer, 2);

    if (slot != NULL) {
        slot[0] = (uint8_t)value;
        slot[1] = (uint8_t)(value >> 8);
    }
}

void nethernet_byte_writer_u32le(nethernet_byte_writer *writer, const uint32_t value)
{
    uint8_t *slot = byte_writer_take(writer, 4);

    if (slot != NULL) {
        slot[0] = (uint8_t)value;
        slot[1] = (uint8_t)(value >> 8);
        slot[2] = (uint8_t)(value >> 16);
        slot[3] = (uint8_t)(value >> 24);
    }
}

void nethernet_byte_writer_u64le(nethernet_byte_writer *writer, const uint64_t value)
{
    uint8_t *slot = byte_writer_take(writer, 8);

    if (slot != NULL) {
        for (unsigned index = 0; index < 8; index++) {
            slot[index] = (uint8_t)(value >> (8u * index));
        }
    }
}

void nethernet_byte_writer_bytes(nethernet_byte_writer *writer, const void *data, const size_t size)
{
    uint8_t *slot = byte_writer_take(writer, size);

    if (slot != NULL && size != 0) {
        memcpy(slot, data, size);
    }
}

void nethernet_byte_writer_fill(nethernet_byte_writer *writer, const uint8_t value, const size_t size)
{
    uint8_t *slot = byte_writer_take(writer, size);

    if (slot != NULL && size != 0) {
        memset(slot, value, size);
    }
}

size_t nethernet_byte_writer_size(const nethernet_byte_writer *writer)
{
    return writer->size;
}

size_t nethernet_byte_writer_remaining(const nethernet_byte_writer *writer)
{
    return writer->failed ? 0 : writer->capacity - writer->size;
}

bool nethernet_byte_writer_failed(const nethernet_byte_writer *writer)
{
    return writer->failed;
}
