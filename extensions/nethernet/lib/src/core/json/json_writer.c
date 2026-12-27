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
 * @file json_writer.c
 * @brief Compact JSON writer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/json/json_writer.h"

#include <string.h>

#include "core/encoding/bounded_text.h"

#define WRITER_VALUE_U00 "u00"
#define WRITER_KEY_NULL  "null"
#define WRITER_KEY_TRUE  "true"
#define WRITER_KEY_FALSE "false"

void nethernet_json_writer_init(nethernet_json_writer *writer, char *buffer, const size_t capacity)
{
    memset(writer, 0, sizeof(*writer));
    nethernet_text_builder_init(&writer->text, buffer, capacity);
    writer->first[0] = true;
}

static void json_writer_separate(nethernet_json_writer *writer)
{
    if (writer->after_key) {
        writer->after_key = false;

        return;
    }

    if (!writer->first[writer->depth]) {
        nethernet_text_builder_append(&writer->text, ",", 1);
    }

    writer->first[writer->depth] = false;
}

static void json_writer_open(nethernet_json_writer *writer, const char bracket)
{
    json_writer_separate(writer);

    if (writer->depth == NETHERNET_JSON_DEPTH_LIMIT) {
        writer->failed = true;

        return;
    }

    nethernet_text_builder_append(&writer->text, &bracket, 1);
    writer->first[++writer->depth] = true;
}

static void json_writer_close(nethernet_json_writer *writer, const char bracket)
{
    if (writer->depth == 0 || writer->after_key) {
        writer->failed = true;

        return;
    }

    nethernet_text_builder_append(&writer->text, &bracket, 1);
    --writer->depth;
}

void nethernet_json_writer_begin_object(nethernet_json_writer *writer)
{
    json_writer_open(writer, '{');
}

void nethernet_json_writer_end_object(nethernet_json_writer *writer)
{
    json_writer_close(writer, '}');
}

void nethernet_json_writer_begin_array(nethernet_json_writer *writer)
{
    json_writer_open(writer, '[');
}

void nethernet_json_writer_end_array(nethernet_json_writer *writer)
{
    json_writer_close(writer, ']');
}

static void json_writer_escaped(nethernet_json_writer *writer, const char *text, const size_t size)
{
    static const char hex[] = "0123456789abcdef";
    nethernet_text_builder_append(&writer->text, "\"", 1);
    size_t run = 0;

    for (size_t index = 0; index < size; ++index) {
        const unsigned char character = (unsigned char)text[index];
        char escape[6] = {'\\', 0, 0, 0, 0, 0};
        size_t length = 2;

        switch (character) {
        case '"':
            escape[1] = '"';

            break;
        case '\\':
            escape[1] = '\\';

            break;
        case '\n':
            escape[1] = 'n';

            break;
        case '\r':
            escape[1] = 'r';

            break;
        case '\t':
            escape[1] = 't';

            break;
        default:
            if (character >= 0x20) {
                continue;
            }

            memcpy(escape + 1, WRITER_VALUE_U00, 3);
            escape[4] = hex[character >> 4];
            escape[5] = hex[character & 15u];
            length = 6;

            break;
        }

        nethernet_text_builder_append(&writer->text, text + run, index - run);
        nethernet_text_builder_append(&writer->text, escape, length);
        run = index + 1;
    }

    nethernet_text_builder_append(&writer->text, text + run, size - run);
    nethernet_text_builder_append(&writer->text, "\"", 1);
}

void nethernet_json_writer_key(nethernet_json_writer *writer, const char *key)
{
    if (writer->depth == 0 || writer->after_key) {
        writer->failed = true;

        return;
    }

    json_writer_separate(writer);
    json_writer_escaped(writer, key, nethernet_bounded_length(key, NETHERNET_TEXT_LIMIT));
    nethernet_text_builder_append(&writer->text, ":", 1);
    writer->after_key = true;
}

void nethernet_json_writer_string_bytes(nethernet_json_writer *writer, const char *text, const size_t size)
{
    json_writer_separate(writer);
    json_writer_escaped(writer, text, size);
}

void nethernet_json_writer_string(nethernet_json_writer *writer, const char *text)
{
    nethernet_json_writer_string_bytes(writer, text, nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT));
}

void nethernet_json_writer_integer(nethernet_json_writer *writer, const int64_t value)
{
    json_writer_separate(writer);

    if (value < 0) {
        nethernet_text_builder_append(&writer->text, "-", 1);
    }

    nethernet_text_builder_append_decimal(&writer->text, value < 0 ? 0 - (uint64_t)value : (uint64_t)value);
}

void nethernet_json_writer_unsigned(nethernet_json_writer *writer, const uint64_t value)
{
    json_writer_separate(writer);
    nethernet_text_builder_append_decimal(&writer->text, value);
}

void nethernet_json_writer_null(nethernet_json_writer *writer)
{
    json_writer_separate(writer);
    nethernet_text_builder_append_string(&writer->text, WRITER_KEY_NULL);
}

void nethernet_json_writer_boolean(nethernet_json_writer *writer, const bool value)
{
    json_writer_separate(writer);
    nethernet_text_builder_append_string(&writer->text, value ? WRITER_KEY_TRUE : WRITER_KEY_FALSE);
}

nethernet_status nethernet_json_writer_finish(nethernet_json_writer *writer, size_t *out_size)
{
    *out_size = writer->text.size;

    if (writer->failed || writer->depth != 0 || writer->after_key || writer->first[0]) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    return nethernet_text_builder_finish(&writer->text) ? NETHERNET_STATUS_OK : NETHERNET_STATUS_BUFFER_TOO_SMALL;
}
