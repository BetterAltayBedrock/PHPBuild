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
 * @file http_form.c
 * @brief Bodies of type application/x-www-form-urlencoded.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_form.h"

static void form_encode(nethernet_text_builder *builder, const char *text)
{
    static const char digits[] = "0123456789ABCDEF";

    for (const unsigned char *cursor = (const unsigned char *)text; *cursor != '\0'; ++cursor) {
        const unsigned char character = *cursor;
        const bool plain = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                           (character >= '0' && character <= '9') || character == '-' || character == '.' ||
                           character == '_' || character == '~';

        if (plain) {
            nethernet_text_builder_append(builder, (const char *)cursor, 1);
        } else {
            const char escaped[3] = {'%', digits[character >> 4], digits[character & 15]};
            nethernet_text_builder_append(builder, escaped, 3);
        }
    }
}

void nethernet_http_form_append(nethernet_text_builder *builder, const char *name, const char *value)
{
    if (builder->size > 0) {
        nethernet_text_builder_append(builder, "&", 1);
    }

    form_encode(builder, name);
    nethernet_text_builder_append(builder, "=", 1);
    form_encode(builder, value);
}
