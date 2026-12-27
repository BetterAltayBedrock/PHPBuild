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
 * @file bytes.h
 * @brief Byte and text views shared by the transport and the protocol API.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_BYTES_H
#define NETHERNET_BYTES_H

#include <stddef.h>

/** @brief Bytes that the view does not own. */
typedef struct nethernet_bytes {
    const void *data; /**< Bytes; may be null when @c size is zero. */
    size_t size;      /**< Number of bytes. */
} nethernet_bytes;

/**
 * @brief Characters that the view does not own and that are not terminated.
 *
 * The protocol carries text as UTF-8 without validating it; a view holds exactly the bytes that arrived or that
 * will be sent.
 */
typedef struct nethernet_text {
    const char *data; /**< First character; may be null when @c size is zero. */
    size_t size;      /**< Number of bytes. */
} nethernet_text;

/** @brief Builds a text view of a string literal without measuring it at run time. */
#define NETHERNET_TEXT(literal) ((nethernet_text){.data = (literal), .size = sizeof(literal) - 1U})

#endif /* NETHERNET_BYTES_H */
