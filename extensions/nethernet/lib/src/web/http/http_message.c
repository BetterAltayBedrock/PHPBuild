/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file http_message.c
 * @brief Parsed HTTP/1.1 request or response.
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

nethernet_text_view nethernet_http_message_path(const nethernet_http_message *message)
{
    nethernet_text_view path = message->target;
    const char *query = path.size > 0 ? memchr(path.data, '?', path.size) : NULL;

    if (query != NULL) {
        path.size = (size_t)(query - path.data);
    }

    return path;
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
