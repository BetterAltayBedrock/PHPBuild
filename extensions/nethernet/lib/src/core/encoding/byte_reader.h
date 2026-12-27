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
 * @file byte_reader.h
 * @brief Bounds-checked reader over a byte range, for parsing network formats.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_BYTE_READER_H
#define NETHERNET_CORE_ENCODING_BYTE_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Cursor over immutable bytes.
 *
 * A read past the end marks the reader as failed; every later read returns zero or null. Parsers
 * read a whole structure and check nethernet_byte_reader_failed() once.
 */
typedef struct nethernet_byte_reader {
    const uint8_t *data; /**< First byte of the range. */
    size_t size;         /**< Number of bytes in the range. */
    size_t offset;       /**< Bytes consumed so far. */
    bool failed;         /**< Set by the first read past the end. */
} nethernet_byte_reader;

/**
 * @brief Starts reading a byte range.
 *
 * @param reader Reader to initialize.
 * @param data   First byte; may be null when @p size is zero.
 * @param size   Number of bytes.
 */
void nethernet_byte_reader_init(nethernet_byte_reader *reader, const void *data, size_t size);

/** @brief Reads one byte. */
uint8_t nethernet_byte_reader_u8(nethernet_byte_reader *reader);

/** @brief Reads a 16-bit big-endian value. */
uint16_t nethernet_byte_reader_u16be(nethernet_byte_reader *reader);

/** @brief Reads a 32-bit big-endian value. */
uint32_t nethernet_byte_reader_u32be(nethernet_byte_reader *reader);

/** @brief Reads a 64-bit big-endian value. */
uint64_t nethernet_byte_reader_u64be(nethernet_byte_reader *reader);

/** @brief Reads a 16-bit little-endian value. */
uint16_t nethernet_byte_reader_u16le(nethernet_byte_reader *reader);

/** @brief Reads a 32-bit little-endian value. */
uint32_t nethernet_byte_reader_u32le(nethernet_byte_reader *reader);

/** @brief Reads a 64-bit little-endian value. */
uint64_t nethernet_byte_reader_u64le(nethernet_byte_reader *reader);

/**
 * @brief Consumes @p size bytes and returns a view of them.
 *
 * @param reader Reader.
 * @param size   Number of bytes.
 * @return Pointer into the range, or null when fewer bytes remain or the reader has failed.
 */
const uint8_t *nethernet_byte_reader_bytes(nethernet_byte_reader *reader, size_t size);

/**
 * @brief Consumes @p size bytes without returning them.
 *
 * @param reader Reader.
 * @param size   Number of bytes.
 */
void nethernet_byte_reader_skip(nethernet_byte_reader *reader, size_t size);

/** @brief Returns the number of unread bytes; zero once failed. */
size_t nethernet_byte_reader_remaining(const nethernet_byte_reader *reader);

/** @brief Returns true when a read went past the end. */
bool nethernet_byte_reader_failed(const nethernet_byte_reader *reader);

#endif /* NETHERNET_CORE_ENCODING_BYTE_READER_H */
