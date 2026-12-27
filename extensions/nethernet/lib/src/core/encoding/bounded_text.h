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
 * @file bounded_text.h
 * @brief Length of terminated text read within a limit.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_BOUNDED_TEXT_H
#define NETHERNET_CORE_ENCODING_BOUNDED_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/** @brief Longest text accepted where a caller sets no tighter limit, without terminator. */
#define NETHERNET_TEXT_LIMIT 65535u

/** @brief Longest PEM bundle or key set accepted, without terminator. */
#define NETHERNET_PEM_TEXT_LIMIT (4u * 1024u * 1024u)

/**
 * @brief Measures terminated text without reading past a limit.
 *
 * @param text  Terminated text; not null.
 * @param limit Most bytes examined.
 * @return The length, or @p limit when no terminator lies within the first @p limit bytes.
 */
static inline size_t nethernet_bounded_length(const char *text, const size_t limit)
{
    const char *end = memchr(text, '\0', limit);

    return end != NULL ? (size_t)(end - text) : limit;
}

/**
 * @brief Measures terminated text and tells whether it fits a limit, so that a longer one is refused instead of
 * being cut.
 *
 * @param text     Terminated text; not null.
 * @param limit    Longest length accepted.
 * @param out_size Receives the length, or @p limit + 1 for a longer text.
 * @return True when the text is at most @p limit bytes long.
 */
static inline bool nethernet_bounded_measure(const char *text, const size_t limit, size_t *out_size)
{
    *out_size = nethernet_bounded_length(text, limit + 1);

    return *out_size <= limit;
}

/** @brief Length of the text held in a character array, which is examined no further than its last element. */
#define NETHERNET_ARRAY_TEXT_LENGTH(array) nethernet_bounded_length((array), sizeof(array) - 1u)

/**
 * @brief Copies terminated text into a buffer when it fits with its terminator; a longer text is refused, not cut.
 *
 * @param destination Buffer of @p capacity bytes; holds the empty text when the copy is refused.
 * @param capacity    Size of @p destination, at least one.
 * @param text        Terminated text; not null.
 * @return True when the text was copied.
 */
static inline bool nethernet_bounded_copy(char *destination, const size_t capacity, const char *text)
{
    const size_t size = nethernet_bounded_length(text, capacity);

    if (size >= capacity) {
        destination[0] = '\0';

        return false;
    }

    memcpy(destination, text, size);
    destination[size] = '\0';

    return true;
}

/** @brief Copies terminated text into a character array; see nethernet_bounded_copy(). */
#define NETHERNET_ARRAY_TEXT_COPY(array, text) nethernet_bounded_copy((array), sizeof(array), (text))

/** @brief Returns true when snprintf(), whose result is @p written, put the whole text into @p capacity bytes. */
static inline bool nethernet_format_fits(const int written, const size_t capacity)
{
    return written >= 0 && (size_t)written < capacity;
}

/** @brief Length of a string literal, without its terminator. */
#define NETHERNET_LITERAL_LENGTH(literal) (sizeof(literal) - 1u)

#endif /* NETHERNET_CORE_ENCODING_BOUNDED_TEXT_H */
