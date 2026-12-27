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
 * @file json_reader.h
 * @brief Validating JSON reader (RFC 8259) that indexes a document into a flat token array without copying.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_JSON_JSON_READER_H
#define NETHERNET_CORE_JSON_JSON_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

#define NETHERNET_JSON_DEPTH_LIMIT 32u /**< Deepest nesting accepted. */

/** @brief Kind of a token. */
typedef enum nethernet_json_type {
    NETHERNET_JSON_NULL = 0, /**< null */
    NETHERNET_JSON_FALSE,    /**< false */
    NETHERNET_JSON_TRUE,     /**< true */
    NETHERNET_JSON_NUMBER,   /**< Number. */
    NETHERNET_JSON_STRING,   /**< String; the text excludes the quotes and keeps the escapes. */
    NETHERNET_JSON_ARRAY,    /**< Array. */
    NETHERNET_JSON_OBJECT,   /**< Object; its children alternate key and value. */
} nethernet_json_type;

/** @brief One value of the document. */
typedef struct nethernet_json_token {
    nethernet_json_type type; /**< Kind. */
    uint32_t start;           /**< Offset of the text. */
    uint32_t length;          /**< Length of the text. */
    uint32_t children;        /**< Direct children: elements, or keys plus values. */
    uint32_t end;             /**< Index of the first token after this one and its descendants. */
} nethernet_json_token;

/** @brief Indexed document. */
typedef struct nethernet_json_document {
    const char *text;             /**< Parsed text. */
    nethernet_json_token *tokens; /**< Tokens in document order; the root is the first. */
    size_t count;                 /**< Tokens used. */
} nethernet_json_document;

/**
 * @brief Parses a whole document.
 *
 * @param text     JSON text; must outlive the document.
 * @param size     Text size; at most UINT32_MAX.
 * @param tokens   Token storage.
 * @param capacity Tokens available.
 * @param out      Receives the document.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, or NETHERNET_STATUS_LIMIT_REACHED when the tokens or the
 * depth
 *         limit run out.
 */
nethernet_status nethernet_json_parse(const char *text, size_t size, nethernet_json_token *tokens, size_t capacity,
                                      nethernet_json_document *out);

/**
 * @brief Finds the value of a member.
 *
 * @param document Document.
 * @param object   Index of an object token.
 * @param key      Member name, compared after unescaping.
 * @return Index of the value, or SIZE_MAX when absent or when @p object is not an object.
 */
size_t nethernet_json_member(const nethernet_json_document *document, size_t object, const char *key);

/**
 * @brief Returns the index of an element of an array.
 *
 * @param document Document.
 * @param array    Index of an array token.
 * @param position Element position.
 * @return Index of the element, or SIZE_MAX.
 */
size_t nethernet_json_element(const nethernet_json_document *document, size_t array, size_t position);

/**
 * @brief Unescapes a string token into UTF-8.
 *
 * @param document Document.
 * @param index    Index of a string token.
 * @param buffer   Destination; a terminator is written after the text.
 * @param capacity Destination size.
 * @param out_size Receives the length without terminator.
 * @return False when the token is not a string, an escape is invalid or names the zero character, or the destination is
 *         too small.
 */
bool nethernet_json_string(const nethernet_json_document *document, size_t index, char *buffer, size_t capacity,
                           size_t *out_size);

/**
 * @brief Reads an integral number.
 *
 * @param document Document.
 * @param index    Index of a number token.
 * @param out      Receives the value.
 * @return False for other tokens, fractions, exponents or values outside int64_t.
 */
bool nethernet_json_integer(const nethernet_json_document *document, size_t index, int64_t *out);

/** @brief Returns the type of a token, or NETHERNET_JSON_NULL for SIZE_MAX. */
nethernet_json_type nethernet_json_type_of(const nethernet_json_document *document, size_t index);

#endif /* NETHERNET_CORE_JSON_JSON_READER_H */
