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
 * @file byte_writer.h
 * @brief Bounds-checked writer into a fixed buffer, for building network formats.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_BYTE_WRITER_H
#define NETHERNET_CORE_ENCODING_BYTE_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Cursor over a caller-owned buffer.
 *
 * A write that does not fit writes nothing and marks the writer as failed; later writes are
 * ignored. Builders write a whole structure and check nethernet_byte_writer_failed() once.
 */
typedef struct nethernet_byte_writer {
    uint8_t *data;   /**< Destination buffer. */
    size_t capacity; /**< Size of the buffer. */
    size_t size;     /**< Bytes written so far. */
    bool failed;     /**< Set by the first write that did not fit. */
} nethernet_byte_writer;

/**
 * @brief Starts writing into a buffer.
 *
 * @param writer   Writer to initialize.
 * @param data     Destination; may be null when @p capacity is zero.
 * @param capacity Size of @p data.
 */
void nethernet_byte_writer_init(nethernet_byte_writer *writer, void *data, size_t capacity);

/** @brief Writes one byte. */
void nethernet_byte_writer_u8(nethernet_byte_writer *writer, uint8_t value);

/** @brief Writes a 16-bit value in big-endian order. */
void nethernet_byte_writer_u16be(nethernet_byte_writer *writer, uint16_t value);

/** @brief Writes a 32-bit value in big-endian order. */
void nethernet_byte_writer_u32be(nethernet_byte_writer *writer, uint32_t value);

/** @brief Writes a 64-bit value in big-endian order. */
void nethernet_byte_writer_u64be(nethernet_byte_writer *writer, uint64_t value);

/** @brief Writes a 16-bit value in little-endian order. */
void nethernet_byte_writer_u16le(nethernet_byte_writer *writer, uint16_t value);

/** @brief Writes a 32-bit value in little-endian order. */
void nethernet_byte_writer_u32le(nethernet_byte_writer *writer, uint32_t value);

/** @brief Writes a 64-bit value in little-endian order. */
void nethernet_byte_writer_u64le(nethernet_byte_writer *writer, uint64_t value);

/**
 * @brief Copies bytes.
 *
 * @param writer Writer.
 * @param data   Source; may be null when @p size is zero.
 * @param size   Number of bytes.
 */
void nethernet_byte_writer_bytes(nethernet_byte_writer *writer, const void *data, size_t size);

/**
 * @brief Writes @p size copies of @p value.
 *
 * @param writer Writer.
 * @param value  Byte to repeat.
 * @param size   Number of bytes.
 */
void nethernet_byte_writer_fill(nethernet_byte_writer *writer, uint8_t value, size_t size);

/** @brief Returns the number of bytes written. */
size_t nethernet_byte_writer_size(const nethernet_byte_writer *writer);

/** @brief Returns the free space left; zero once failed. */
size_t nethernet_byte_writer_remaining(const nethernet_byte_writer *writer);

/** @brief Returns true when a write did not fit. */
bool nethernet_byte_writer_failed(const nethernet_byte_writer *writer);

#endif /* NETHERNET_CORE_ENCODING_BYTE_WRITER_H */
