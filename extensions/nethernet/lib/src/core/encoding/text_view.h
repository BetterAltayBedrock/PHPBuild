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
 * @file text_view.h
 * @brief Read-only view of text inside a larger buffer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_TEXT_VIEW_H
#define NETHERNET_CORE_ENCODING_TEXT_VIEW_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "core/encoding/bounded_text.h"

/** @brief Characters that are not terminated. */
typedef struct nethernet_text_view {
    const char *data; /**< First character, or null for an absent value. */
    size_t size;      /**< Number of characters. */
} nethernet_text_view;

/** @brief Returns true when the view holds exactly the C string @p text. */
static inline bool nethernet_text_view_equals(const nethernet_text_view view, const char *text)
{
    const size_t size = nethernet_bounded_length(text, view.size + 1);

    return view.size == size && (size == 0 || memcmp(view.data, text, size) == 0);
}

/**
 * @brief Copies the view into a terminated buffer.
 *
 * @param view     Source.
 * @param buffer   Destination.
 * @param capacity Destination size, terminator included.
 * @return False when the view does not fit; the buffer then holds an empty string.
 */
static inline bool nethernet_text_view_copy(const nethernet_text_view view, char *buffer, const size_t capacity)
{
    if (capacity == 0) {
        return false;
    }

    if (view.size >= capacity) {
        buffer[0] = '\0';

        return false;
    }

    if (view.size > 0) {
        memcpy(buffer, view.data, view.size);
    }

    buffer[view.size] = '\0';

    return true;
}

#endif /* NETHERNET_CORE_ENCODING_TEXT_VIEW_H */
