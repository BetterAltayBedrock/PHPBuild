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
 * @file json_reader.c
 * @brief Validating JSON reader.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/json/json_reader.h"

#include <string.h>

#include "core/encoding/bounded_text.h"

#define JSON_VALUE_TRUE  "true"
#define JSON_VALUE_FALSE "false"
#define JSON_VALUE_NULL  "null"

typedef struct json_parser {
    const char *text;
    size_t size;
    size_t offset;
    nethernet_json_token *tokens;
    size_t capacity;
    size_t count;
    unsigned depth;
    nethernet_status status;
} json_parser;

/* Characters that follow a backslash in a simple escape, in the order of their decoded values. */
#define JSON_SIMPLE_ESCAPES "\"\\/bfnrt"

/* Longest object key compared after resolving its escapes. */
#define JSON_KEY_LIMIT 256U

static void json_skip_space(json_parser *parser)
{
    while (parser->offset < parser->size) {
        const char character = parser->text[parser->offset];

        if (character != ' ' && character != '\t' && character != '\n' && character != '\r') {
            return;
        }

        ++parser->offset;
    }
}

static bool json_fail(json_parser *parser, const nethernet_status status)
{
    if (parser->status == NETHERNET_STATUS_OK) {
        parser->status = status;
    }

    return false;
}

static size_t json_new_token(json_parser *parser, const nethernet_json_type type)
{
    if (parser->count == parser->capacity) {
        json_fail(parser, NETHERNET_STATUS_LIMIT_REACHED);

        return SIZE_MAX;
    }

    const size_t index = parser->count++;
    parser->tokens[index] = (nethernet_json_token){.type = type, .start = (uint32_t)parser->offset};

    return index;
}

static int json_hex(const char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }

    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }

    return character >= 'A' && character <= 'F' ? character - 'A' + 10 : -1;
}

/* Checks the escape sequence after a backslash and moves past it. */
static bool json_scan_escape(json_parser *parser)
{
    const char escape = parser->text[parser->offset++];

    if (escape != 'u') {
        return escape != '\0' && strchr(JSON_SIMPLE_ESCAPES, escape) != NULL;
    }

    for (int digit = 0; digit < 4; ++digit) {
        if (parser->offset >= parser->size || json_hex(parser->text[parser->offset]) < 0) {
            return false;
        }

        ++parser->offset;
    }

    return true;
}

static bool json_scan_string(json_parser *parser)
{
    ++parser->offset;

    while (parser->offset < parser->size) {
        const unsigned char character = (unsigned char)parser->text[parser->offset++];

        if (character == '"') {
            return true;
        }

        if (character < 0x20) {
            return json_fail(parser, NETHERNET_STATUS_MALFORMED);
        }

        if (character != '\\') {
            continue;
        }

        if (parser->offset >= parser->size) {
            break;
        }

        if (!json_scan_escape(parser)) {
            return json_fail(parser, NETHERNET_STATUS_MALFORMED);
        }
    }

    return json_fail(parser, NETHERNET_STATUS_MALFORMED);
}

static bool json_digits(json_parser *parser)
{
    const size_t start = parser->offset;

    while (parser->offset < parser->size && parser->text[parser->offset] >= '0' &&
           parser->text[parser->offset] <= '9') {
        ++parser->offset;
    }

    return parser->offset > start;
}

static bool json_scan_number(json_parser *parser)
{
    if (parser->text[parser->offset] == '-') {
        ++parser->offset;
    }

    if (parser->offset < parser->size && parser->text[parser->offset] == '0') {
        ++parser->offset;
    } else if (!json_digits(parser)) {
        return json_fail(parser, NETHERNET_STATUS_MALFORMED);
    }

    if (parser->offset < parser->size && parser->text[parser->offset] == '.') {
        ++parser->offset;

        if (!json_digits(parser)) {
            return json_fail(parser, NETHERNET_STATUS_MALFORMED);
        }
    }

    if (parser->offset < parser->size && (parser->text[parser->offset] == 'e' || parser->text[parser->offset] == 'E')) {
        ++parser->offset;

        if (parser->offset < parser->size &&
            (parser->text[parser->offset] == '+' || parser->text[parser->offset] == '-')) {
            ++parser->offset;
        }

        if (!json_digits(parser)) {
            return json_fail(parser, NETHERNET_STATUS_MALFORMED);
        }
    }

    return true;
}

static bool json_scan_literal(json_parser *parser, const char *literal)
{
    const size_t size = nethernet_bounded_length(literal, NETHERNET_TEXT_LIMIT);

    if (parser->size - parser->offset < size || memcmp(parser->text + parser->offset, literal, size) != 0) {
        return json_fail(parser, NETHERNET_STATUS_MALFORMED);
    }

    parser->offset += size;

    return true;
}

static bool json_value(json_parser *parser);

static bool json_container(json_parser *parser, const size_t index, const char close, const bool object)
{
    if (++parser->depth > NETHERNET_JSON_DEPTH_LIMIT) {
        return json_fail(parser, NETHERNET_STATUS_LIMIT_REACHED);
    }

    ++parser->offset;
    json_skip_space(parser);

    if (parser->offset < parser->size && parser->text[parser->offset] == close) {
        ++parser->offset;
        --parser->depth;

        return true;
    }

    for (;;) {
        json_skip_space(parser);

        if (object) {
            if (parser->offset >= parser->size || parser->text[parser->offset] != '"' || !json_value(parser)) {
                return json_fail(parser, NETHERNET_STATUS_MALFORMED);
            }

            json_skip_space(parser);

            if (parser->offset >= parser->size || parser->text[parser->offset] != ':') {
                return json_fail(parser, NETHERNET_STATUS_MALFORMED);
            }

            ++parser->offset;
            ++parser->tokens[index].children;
        }

        if (!json_value(parser)) {
            return false;
        }

        ++parser->tokens[index].children;
        json_skip_space(parser);

        if (parser->offset >= parser->size) {
            return json_fail(parser, NETHERNET_STATUS_MALFORMED);
        }

        const char separator = parser->text[parser->offset++];

        if (separator == close) {
            --parser->depth;

            return true;
        }

        if (separator != ',') {
            return json_fail(parser, NETHERNET_STATUS_MALFORMED);
        }
    }
}

static bool json_value(json_parser *parser)
{
    json_skip_space(parser);

    if (parser->offset >= parser->size) {
        return json_fail(parser, NETHERNET_STATUS_MALFORMED);
    }

    const char first = parser->text[parser->offset];
    nethernet_json_type type = NETHERNET_JSON_NUMBER;

    switch (first) {
    case '{':
        type = NETHERNET_JSON_OBJECT;

        break;
    case '[':
        type = NETHERNET_JSON_ARRAY;

        break;
    case '"':
        type = NETHERNET_JSON_STRING;

        break;
    case 't':
        type = NETHERNET_JSON_TRUE;

        break;
    case 'f':
        type = NETHERNET_JSON_FALSE;

        break;
    case 'n':
        type = NETHERNET_JSON_NULL;

        break;
    default:
        if (first != '-' && (first < '0' || first > '9')) {
            return json_fail(parser, NETHERNET_STATUS_MALFORMED);
        }

        break;
    }

    const size_t index = json_new_token(parser, type);

    if (index == SIZE_MAX) {
        return false;
    }

    bool valid;

    switch (type) {
    case NETHERNET_JSON_OBJECT:
    case NETHERNET_JSON_ARRAY:
        valid = json_container(parser, index, type == NETHERNET_JSON_OBJECT ? '}' : ']', type == NETHERNET_JSON_OBJECT);

        break;
    case NETHERNET_JSON_STRING:
        valid = json_scan_string(parser);

        break;
    case NETHERNET_JSON_TRUE:
        valid = json_scan_literal(parser, JSON_VALUE_TRUE);

        break;
    case NETHERNET_JSON_FALSE:
        valid = json_scan_literal(parser, JSON_VALUE_FALSE);

        break;
    case NETHERNET_JSON_NULL:
        valid = json_scan_literal(parser, JSON_VALUE_NULL);

        break;
    default:
        valid = json_scan_number(parser);

        break;
    }

    if (!valid) {
        return false;
    }

    nethernet_json_token *token = &parser->tokens[index];
    const size_t start = token->start + (type == NETHERNET_JSON_STRING ? 1u : 0u);
    const size_t end = parser->offset - (type == NETHERNET_JSON_STRING ? 1u : 0u);
    token->start = (uint32_t)start;
    token->length = (uint32_t)(end - start);
    token->end = (uint32_t)parser->count;

    return true;
}

nethernet_status nethernet_json_parse(const char *text, const size_t size, nethernet_json_token *tokens,
                                      const size_t capacity, nethernet_json_document *out)
{
    if (text == NULL || size > UINT32_MAX) {
        return NETHERNET_STATUS_MALFORMED;
    }

    json_parser parser = {
        .text = text,
        .size = size,
        .offset = 0,
        .tokens = tokens,
        .capacity = capacity,
        .count = 0,
        .depth = 0,
        .status = NETHERNET_STATUS_OK,
    };

    if (json_value(&parser)) {
        json_skip_space(&parser);

        if (parser.offset != size) {
            json_fail(&parser, NETHERNET_STATUS_MALFORMED);
        }
    }

    *out = (nethernet_json_document){
        .text = text,
        .tokens = tokens,
        .count = parser.status == NETHERNET_STATUS_OK ? parser.count : 0,
    };

    return parser.status;
}

nethernet_json_type nethernet_json_type_of(const nethernet_json_document *document, const size_t index)
{
    return index < document->count ? document->tokens[index].type : NETHERNET_JSON_NULL;
}

/* Compares a string token with a C string, resolving escapes. */
static bool json_key_equals(const nethernet_json_document *document, const size_t index, const char *key)
{
    char buffer[JSON_KEY_LIMIT];
    size_t size = 0;
    const nethernet_json_token *token = &document->tokens[index];
    const size_t key_size = nethernet_bounded_length(key, NETHERNET_TEXT_LIMIT);

    if (memchr(document->text + token->start, '\\', token->length) == NULL) {
        return token->length == key_size && memcmp(document->text + token->start, key, key_size) == 0;
    }

    if (key_size > sizeof(buffer) || !nethernet_json_string(document, index, buffer, sizeof(buffer), &size)) {
        return false;
    }

    return size == key_size && memcmp(buffer, key, key_size) == 0;
}

size_t nethernet_json_member(const nethernet_json_document *document, const size_t object, const char *key)
{
    if (nethernet_json_type_of(document, object) != NETHERNET_JSON_OBJECT) {
        return SIZE_MAX;
    }

    size_t index = object + 1;

    for (uint32_t pair = 0; pair < document->tokens[object].children / 2; ++pair) {
        const size_t value = index + 1;

        if (json_key_equals(document, index, key)) {
            return value;
        }

        index = document->tokens[value].end;
    }

    return SIZE_MAX;
}

size_t nethernet_json_element(const nethernet_json_document *document, const size_t array, const size_t position)
{
    if (nethernet_json_type_of(document, array) != NETHERNET_JSON_ARRAY ||
        position >= document->tokens[array].children) {
        return SIZE_MAX;
    }

    size_t index = array + 1;

    for (size_t skipped = 0; skipped < position; ++skipped) {
        index = document->tokens[index].end;
    }

    return index;
}

static size_t json_utf8(const uint32_t code, char *out)
{
    if (code < 0x80) {
        out[0] = (char)code;

        return 1;
    }

    if (code < 0x800) {
        out[0] = (char)(0xc0 | code >> 6);
        out[1] = (char)(0x80 | (code & 0x3f));

        return 2;
    }

    if (code < 0x10000) {
        out[0] = (char)(0xe0 | code >> 12);
        out[1] = (char)(0x80 | (code >> 6 & 0x3f));
        out[2] = (char)(0x80 | (code & 0x3f));

        return 3;
    }

    out[0] = (char)(0xf0 | code >> 18);
    out[1] = (char)(0x80 | (code >> 12 & 0x3f));
    out[2] = (char)(0x80 | (code >> 6 & 0x3f));
    out[3] = (char)(0x80 | (code & 0x3f));

    return 4;
}

static uint32_t json_read_hex4(const char *text)
{
    uint32_t value = 0;

    for (int digit = 0; digit < 4; ++digit) {
        value = value << 4 | (uint32_t)json_hex(text[digit]);
    }

    return value;
}

/* Refuses unpaired surrogates and the zero character, which would end the text early for a reader of C strings. */
static bool json_unescape_code(const char *text, const size_t length, size_t *position, uint32_t *out_code)
{
    uint32_t code = json_read_hex4(text + *position);
    *position += 4;

    if (code == 0 || (code >= 0xdc00 && code <= 0xdfff)) {
        return false;
    }

    if (code >= 0xd800 && code <= 0xdbff) {
        if (*position + 6 > length || text[*position] != '\\' || text[*position + 1] != 'u') {
            return false;
        }

        const uint32_t low = json_read_hex4(text + *position + 2);

        if (low < 0xdc00 || low > 0xdfff) {
            return false;
        }

        *position += 6;
        code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
    }

    *out_code = code;

    return true;
}

/* Decodes the escape sequence at @p position into UTF-8. */
static bool json_unescape(const char *text, const size_t length, size_t *position, char encoded[4], size_t *out_size)
{
    static const char escapes[] = JSON_SIMPLE_ESCAPES;
    static const char targets[] = "\"\\/\b\f\n\r\t";
    const char escape = text[(*position)++];
    uint32_t code = 0;

    if (escape == 'u') {
        if (!json_unescape_code(text, length, position, &code)) {
            return false;
        }

        *out_size = json_utf8(code, encoded);

        return true;
    }

    const char *const found = strchr(escapes, escape);
    encoded[0] = found != NULL ? targets[found - escapes] : escape;
    *out_size = 1;

    return true;
}

bool nethernet_json_string(const nethernet_json_document *document, const size_t index, char *buffer,
                           const size_t capacity, size_t *out_size)
{
    if (nethernet_json_type_of(document, index) != NETHERNET_JSON_STRING || capacity == 0) {
        return false;
    }

    const nethernet_json_token *token = &document->tokens[index];
    const char *text = document->text + token->start;
    size_t written = 0;

    for (size_t position = 0; position < token->length;) {
        char encoded[4];
        size_t size = 1;
        encoded[0] = text[position++];

        if (encoded[0] == '\\' && !json_unescape(text, token->length, &position, encoded, &size)) {
            return false;
        }

        if (written + size >= capacity) {
            return false;
        }

        memcpy(buffer + written, encoded, size);
        written += size;
    }

    buffer[written] = '\0';
    *out_size = written;

    return true;
}

bool nethernet_json_integer(const nethernet_json_document *document, const size_t index, int64_t *out)
{
    if (nethernet_json_type_of(document, index) != NETHERNET_JSON_NUMBER) {
        return false;
    }

    const nethernet_json_token *token = &document->tokens[index];
    const char *text = document->text + token->start;
    const bool negative = text[0] == '-';
    const uint64_t limit = negative ? (uint64_t)INT64_MAX + 1u : (uint64_t)INT64_MAX;
    uint64_t value = 0;

    for (size_t position = negative ? 1 : 0; position < token->length; ++position) {
        if (text[position] < '0' || text[position] > '9') {
            return false;
        }

        const uint64_t digit = (uint64_t)(text[position] - '0');

        if (value > (limit - digit) / 10) {
            return false;
        }

        value = (value * 10) + digit;
    }

    *out = negative ? (int64_t)(0 - value) : (int64_t)value;

    return true;
}
