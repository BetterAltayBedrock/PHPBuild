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
 * @file text_builder.c
 * @brief Appends text to a fixed buffer while counting the full length.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/text_builder.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"

void nethernet_text_builder_init(nethernet_text_builder *builder, char *buffer, const size_t capacity)
{
    *builder = (nethernet_text_builder){.buffer = buffer, .capacity = buffer != NULL ? capacity : 0, .size = 0};
}

void nethernet_text_builder_append(nethernet_text_builder *builder, const char *text, const size_t size)
{
    if (size > 0 && builder->size + size <= builder->capacity) {
        memcpy(builder->buffer + builder->size, text, size);
    }

    builder->size += size;
}

void nethernet_text_builder_append_string(nethernet_text_builder *builder, const char *text)
{
    nethernet_text_builder_append(builder, text, nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT));
}

void nethernet_text_builder_append_decimal(nethernet_text_builder *builder, const uint64_t value)
{
    char digits[24];
    nethernet_text_builder_append(builder, digits, nethernet_decimal_format_u64(value, digits, sizeof(digits)));
}

void nethernet_text_builder_append_hex(nethernet_text_builder *builder, const uint8_t *bytes, const size_t size,
                                       const char separator)
{
    static const char digits[] = "0123456789ABCDEF";

    for (size_t index = 0; index < size; ++index) {
        const char pair[3] = {digits[bytes[index] >> 4], digits[bytes[index] & 0x0fu], separator};
        nethernet_text_builder_append(builder, pair, separator != '\0' && index + 1 < size ? 3 : 2);
    }
}

bool nethernet_text_builder_finish(nethernet_text_builder *builder)
{
    if (builder->size < builder->capacity) {
        builder->buffer[builder->size] = '\0';

        return true;
    }

    return false;
}
