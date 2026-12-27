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
 * @file http_message.c
 * @brief Parsed HTTP/1.1 request or response.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_message.h"

#include "core/encoding/bounded_text.h"

static char http_lower(const char character)
{
    if (character >= 'A' && character <= 'Z') {
        return (char)(character - 'A' + 'a');
    }

    return character;
}

bool nethernet_http_text_equal_ignoring_case(const nethernet_text_view view, const char *text)
{
    const size_t size = nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT);

    if (view.data == NULL || view.size != size) {
        return false;
    }

    for (size_t index = 0; index < size; ++index) {
        if (http_lower(view.data[index]) != http_lower(text[index])) {
            return false;
        }
    }

    return true;
}

nethernet_text_view nethernet_http_message_header(const nethernet_http_message *message, const char *name)
{
    for (size_t index = 0; index < message->header_count; ++index) {
        if (nethernet_http_text_equal_ignoring_case(message->headers[index].name, name)) {
            return message->headers[index].value;
        }
    }

    return (nethernet_text_view){.data = NULL, .size = 0};
}

bool nethernet_http_status_is_success(const uint16_t status)
{
    return status >= 200 && status <= 299;
}

bool nethernet_http_is_field_value(const nethernet_text_view value)
{
    for (size_t index = 0; index < value.size; ++index) {
        const unsigned char byte = (unsigned char)value.data[index];

        if ((byte < 0x20 && byte != '\t') || byte == 0x7f) {
            return false;
        }
    }

    return true;
}
