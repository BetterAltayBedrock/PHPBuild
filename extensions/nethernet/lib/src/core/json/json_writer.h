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
 * @file json_writer.h
 * @brief Compact JSON writer with automatic separators; with members written in sorted order it yields canonical JSON.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_JSON_JSON_WRITER_H
#define NETHERNET_CORE_JSON_JSON_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/encoding/text_builder.h"
#include "core/json/json_reader.h"

/** @brief Writer state. */
typedef struct nethernet_json_writer {
    nethernet_text_builder text;                /**< Output. */
    unsigned depth;                             /**< Open containers. */
    bool after_key;                             /**< A member name was written and awaits its value. */
    bool failed;                                /**< Misuse or nesting beyond the limit. */
    bool first[NETHERNET_JSON_DEPTH_LIMIT + 1]; /**< No value written yet at each depth. */
} nethernet_json_writer;

/**
 * @brief Starts a document.
 *
 * @param writer   Writer.
 * @param buffer   Destination, or null to measure.
 * @param capacity Destination size.
 */
void nethernet_json_writer_init(nethernet_json_writer *writer, char *buffer, size_t capacity);

/** @brief Opens an object. */
void nethernet_json_writer_begin_object(nethernet_json_writer *writer);

/** @brief Closes the current object. */
void nethernet_json_writer_end_object(nethernet_json_writer *writer);

/** @brief Opens an array. */
void nethernet_json_writer_begin_array(nethernet_json_writer *writer);

/** @brief Closes the current array. */
void nethernet_json_writer_end_array(nethernet_json_writer *writer);

/** @brief Writes a member name; the next call writes its value. */
void nethernet_json_writer_key(nethernet_json_writer *writer, const char *key);

/** @brief Writes a string value from @p size bytes of UTF-8, escaping as needed. */
void nethernet_json_writer_string_bytes(nethernet_json_writer *writer, const char *text, size_t size);

/** @brief Writes a string value from a C string. */
void nethernet_json_writer_string(nethernet_json_writer *writer, const char *text);

/** @brief Writes an integer value. */
void nethernet_json_writer_integer(nethernet_json_writer *writer, int64_t value);

/** @brief Writes an unsigned integer value. */
void nethernet_json_writer_unsigned(nethernet_json_writer *writer, uint64_t value);

/** @brief Writes null. */
void nethernet_json_writer_null(nethernet_json_writer *writer);

/** @brief Writes true or false. */
void nethernet_json_writer_boolean(nethernet_json_writer *writer, bool value);

/**
 * @brief Ends the document and terminates the text when it fits.
 *
 * @param writer   Writer.
 * @param out_size Receives the length of the document without terminator, also when it did not fit.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_BUFFER_TOO_SMALL, or NETHERNET_STATUS_INVALID_STATE when containers are
 *         left open or the calls did not form a document.
 */
nethernet_status nethernet_json_writer_finish(nethernet_json_writer *writer, size_t *out_size);

#endif /* NETHERNET_CORE_JSON_JSON_WRITER_H */
