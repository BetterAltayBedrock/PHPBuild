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
 * @file text_builder.h
 * @brief Appends text to a fixed buffer while counting the full length, so callers can measure and retry.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_TEXT_BUILDER_H
#define NETHERNET_CORE_ENCODING_TEXT_BUILDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Builder state. */
typedef struct nethernet_text_builder {
    char *buffer;    /**< Destination; may be null to measure only. */
    size_t capacity; /**< Destination size. */
    size_t size;     /**< Length of everything appended, written or not. */
} nethernet_text_builder;

/**
 * @brief Starts an empty text.
 *
 * @param builder  Builder.
 * @param buffer   Destination, or null.
 * @param capacity Destination size.
 */
void nethernet_text_builder_init(nethernet_text_builder *builder, char *buffer, size_t capacity);

/** @brief Appends @p size characters. */
void nethernet_text_builder_append(nethernet_text_builder *builder, const char *text, size_t size);

/** @brief Appends a C string. */
void nethernet_text_builder_append_string(nethernet_text_builder *builder, const char *text);

/** @brief Appends an unsigned number in decimal. */
void nethernet_text_builder_append_decimal(nethernet_text_builder *builder, uint64_t value);

/** @brief Appends bytes as upper-case hexadecimal pairs separated by @p separator, or none when zero. */
void nethernet_text_builder_append_hex(nethernet_text_builder *builder, const uint8_t *bytes, size_t size,
                                       char separator);

/**
 * @brief Terminates the text when it fits.
 *
 * @param builder Builder.
 * @return True when everything, terminator included, was written.
 */
bool nethernet_text_builder_finish(nethernet_text_builder *builder);

#endif /* NETHERNET_CORE_ENCODING_TEXT_BUILDER_H */
