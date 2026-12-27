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
 * @file http_reader.c
 * @brief Incremental reader of one HTTP/1.1 message.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_reader.h"

#include <string.h>

#include "core/base/checked_size.h"
#include "core/encoding/decimal_text.h"
#include "core/memory/allocation.h"
#include "web/http/http_names.h"

#define READER_VALUE_HTTP_1  "HTTP/1."
#define READER_VALUE_CHUNKED "chunked"

/* Longest chunk-size line accepted before its end arrived. */
#define READER_CHUNK_LINE_LIMIT 256u

/* Longest trailer line accepted before its end arrived. */
#define READER_TRAILER_LINE_LIMIT 8192u

void nethernet_http_reader_init(nethernet_http_reader *reader, const nethernet_allocator *allocator,
                                const nethernet_http_reader_kind kind, const size_t limit)
{
    *reader = (nethernet_http_reader){.allocator = allocator, .kind = kind, .limit = limit};
}

void nethernet_http_reader_release(nethernet_http_reader *reader)
{
    if (reader->buffer != NULL) {
        nethernet_release(reader->allocator, reader->buffer, reader->capacity);
    }

    nethernet_http_reader_init(reader, reader->allocator, reader->kind, reader->limit);
}

static nethernet_status reader_append(nethernet_http_reader *reader, const uint8_t *data, const size_t size)
{
    if (size > reader->limit - reader->size) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    if (reader->size + size > reader->capacity) {
        size_t capacity = reader->capacity == 0 ? 1024 : reader->capacity;

        while (capacity < reader->size + size) {
            capacity *= 2;
        }

        capacity = capacity > reader->limit ? reader->limit : capacity;
        uint8_t *grown = nethernet_allocate(reader->allocator, capacity, 1);

        if (grown == NULL) {
            return NETHERNET_STATUS_OUT_OF_MEMORY;
        }

        if (reader->buffer != NULL) {
            memcpy(grown, reader->buffer, reader->size);
            nethernet_release(reader->allocator, reader->buffer, reader->capacity);
        }

        reader->buffer = grown;
        reader->capacity = capacity;
    }

    memcpy(reader->buffer + reader->size, data, size);
    reader->size += size;

    return NETHERNET_STATUS_OK;
}

static size_t reader_find_line(const char *text, const size_t start, const size_t end)
{
    for (size_t index = start; index + 1 < end; ++index) {
        if (text[index] == '\r' && text[index + 1] == '\n') {
            return index;
        }
    }

    return SIZE_MAX;
}

static bool reader_is_token_char(const char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') || strchr("!#$%&'*+-.^_`|~", character) != NULL;
}

static bool reader_parse_version(const nethernet_text_view view, uint8_t *out_minor)
{
    if (view.size != 8 || memcmp(view.data, READER_VALUE_HTTP_1, 7) != 0 ||
        (view.data[7] != '0' && view.data[7] != '1')) {
        return false;
    }

    *out_minor = (uint8_t)(view.data[7] - '0');

    return true;
}

static bool reader_parse_start(nethernet_http_reader *reader, const char *line, const size_t size)
{
    const char *first = memchr(line, ' ', size);
    const char *second = first != NULL ? memchr(first + 1, ' ', size - (size_t)(first - line) - 1) : NULL;
    nethernet_http_message *message = &reader->message;

    if (first == NULL || (second == NULL && reader->kind == NETHERNET_HTTP_READ_REQUEST)) {
        return false;
    }

    if (reader->kind == NETHERNET_HTTP_READ_REQUEST) {
        message->method = (nethernet_text_view){.data = line, .size = (size_t)(first - line)};
        message->target = (nethernet_text_view){.data = first + 1, .size = (size_t)(second - first - 1)};

        for (size_t index = 0; index < message->method.size; ++index) {
            if (!reader_is_token_char(message->method.data[index])) {
                return false;
            }
        }

        return message->method.size > 0 && message->target.size > 0 &&
               reader_parse_version((nethernet_text_view){.data = second + 1,
                                                          .size = size - (size_t)(second - line) - 1},
                                    &message->minor_version);
    }

    const size_t code_end = second != NULL ? (size_t)(second - line) : size;
    uint64_t status = 0;

    if (!reader_parse_version((nethernet_text_view){.data = line, .size = (size_t)(first - line)},
                              &message->minor_version) ||
        code_end - (size_t)(first - line) - 1 != 3 || !nethernet_decimal_parse_u64(first + 1, 3, 999, &status) ||
        status < 100) {
        return false;
    }

    message->status = (uint16_t)status;

    return true;
}

static bool reader_parse_header(nethernet_http_message *message, const char *line, const size_t size)
{
    const char *colon = memchr(line, ':', size);

    if (colon == NULL || colon == line || message->header_count == NETHERNET_HTTP_HEADER_LIMIT) {
        return false;
    }

    for (const char *character = line; character < colon; ++character) {
        if (!reader_is_token_char(*character)) {
            return false;
        }
    }

    const char *value = colon + 1;
    const char *end = line + size;

    while (value < end && (*value == ' ' || *value == '\t')) {
        ++value;
    }

    while (end > value && (end[-1] == ' ' || end[-1] == '\t')) {
        --end;
    }

    const nethernet_text_view content = {.data = value, .size = (size_t)(end - value)};

    if (!nethernet_http_is_field_value(content)) {
        return false;
    }

    message->headers[message->header_count++] = (nethernet_http_header){
        .name = {.data = line, .size = (size_t)(colon - line)},
        .value = content,
    };

    return true;
}

/* Looks for the blank line that ends the head, from where the last search stopped. */
static void reader_locate_head(nethernet_http_reader *reader)
{
    const char *text = (const char *)reader->buffer;
    const size_t head_end = NETHERNET_LITERAL_LENGTH(NETHERNET_HTTP_HEAD_END);

    for (size_t index = reader->progress.head_scanned; index + head_end <= reader->size; ++index) {
        if (memcmp(text + index, NETHERNET_HTTP_HEAD_END, head_end) == 0) {
            reader->progress.head_size = index + head_end;

            return;
        }
    }

    /* The end may straddle this and the next bytes. */
    reader->progress.head_scanned = reader->size >= head_end ? reader->size - (head_end - 1) : 0;
}

/* Parses the start line and headers of a located head; the views point into the buffer as it is now. */
static nethernet_status reader_parse_head(nethernet_http_reader *reader)
{
    const char *text = (const char *)reader->buffer;
    const size_t blank = reader->progress.head_size - NETHERNET_LITERAL_LENGTH(NETHERNET_HTTP_HEAD_END);
    const size_t line_end = reader_find_line(text, 0, blank + 2);
    memset(&reader->message, 0, sizeof(reader->message));

    if (line_end == SIZE_MAX || !reader_parse_start(reader, text, line_end)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    for (size_t start = line_end + 2; start < blank + 2;) {
        const size_t end = reader_find_line(text, start, blank + 2);

        if (text[start] == ' ' || text[start] == '\t' ||
            !reader_parse_header(&reader->message, text + start, end - start)) {
            return NETHERNET_STATUS_MALFORMED;
        }

        start = end + 2;
    }

    return NETHERNET_STATUS_OK;
}

static int reader_hex(char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }

    character = (char)((unsigned char)character | 0x20u);

    return character >= 'a' && character <= 'f' ? character - 'a' + 10 : -1;
}

/* Reads the hexadecimal chunk size of a chunk line, ignoring its extensions. */
static bool reader_chunk_size(const char *text, const size_t start, const size_t line_end, size_t *out_chunk)
{
    size_t chunk = 0;
    size_t digits = 0;

    for (size_t index = start; index < line_end && text[index] != ';'; ++index) {
        const int value = reader_hex(text[index]);
        ++digits;

        if (value < 0 || digits > 8) {
            return false;
        }

        chunk = (chunk * 16) + (size_t)value;
    }

    *out_chunk = chunk;

    return digits > 0;
}

/* Skips the trailer lines after the last chunk; the message ends at the empty line. */
static nethernet_status reader_read_trailers(nethernet_http_reader *reader)
{
    const char *text = (const char *)reader->buffer;

    for (;;) {
        const size_t trailer_end = reader_find_line(text, reader->progress.position, reader->size);

        if (trailer_end == SIZE_MAX) {
            return reader->size - reader->progress.position > READER_TRAILER_LINE_LIMIT ? NETHERNET_STATUS_MALFORMED
                                                                                        : NETHERNET_STATUS_OK;
        }

        if (trailer_end == reader->progress.position) {
            reader->complete = true;

            return NETHERNET_STATUS_OK;
        }

        reader->progress.position = trailer_end + 2;
    }
}

/* Decodes the chunks that arrived whole since the last call. The body is gathered where it arrived, right after the
 * head: what is left of the chunks is always behind it. */
static nethernet_status reader_decode_chunks(nethernet_http_reader *reader)
{
    const char *text = (const char *)reader->buffer;
    nethernet_http_reader_progress *progress = &reader->progress;

    while (progress->framing == NETHERNET_HTTP_FRAMING_CHUNKED) {
        const size_t line_end = reader_find_line(text, progress->position, reader->size);
        size_t chunk = 0;

        if (line_end == SIZE_MAX) {
            return reader->size - progress->position > READER_CHUNK_LINE_LIMIT ? NETHERNET_STATUS_MALFORMED
                                                                               : NETHERNET_STATUS_OK;
        }

        if (!reader_chunk_size(text, progress->position, line_end, &chunk)) {
            return NETHERNET_STATUS_MALFORMED;
        }

        const size_t data = line_end + 2;

        if (chunk == 0) {
            progress->position = data;
            progress->framing = NETHERNET_HTTP_FRAMING_TRAILERS;

            break;
        }

        if (chunk > reader->limit - progress->decoded) {
            return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
        }

        if (reader->size - data < chunk + 2) {
            return NETHERNET_STATUS_OK;
        }

        if (text[data + chunk] != '\r' || text[data + chunk + 1] != '\n') {
            return NETHERNET_STATUS_MALFORMED;
        }

        memmove(reader->buffer + progress->head_size + progress->decoded, reader->buffer + data, chunk);
        progress->decoded += chunk;
        progress->position = data + chunk + 2;
    }

    return reader_read_trailers(reader);
}

static size_t reader_count_header(const nethernet_http_message *message, const char *name)
{
    size_t count = 0;

    for (size_t index = 0; index < message->header_count; ++index) {
        count += nethernet_http_text_equal_ignoring_case(message->headers[index].name, name) ? 1u : 0u;
    }

    return count;
}

/* Decides how the body is delimited once the head is complete. A message that says it twice is refused: a proxy in
 * front could have believed the other one. */
static nethernet_status reader_choose_framing(nethernet_http_reader *reader)
{
    const nethernet_http_message *message = &reader->message;
    const nethernet_text_view encoding =
        nethernet_http_message_header(message, NETHERNET_HTTP_HEADER_TRANSFER_ENCODING);
    const nethernet_text_view length = nethernet_http_message_header(message, NETHERNET_HTTP_HEADER_CONTENT_LENGTH);

    if (reader_count_header(message, NETHERNET_HTTP_HEADER_TRANSFER_ENCODING) +
            reader_count_header(message, NETHERNET_HTTP_HEADER_CONTENT_LENGTH) >
        1) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (encoding.data != NULL) {
        if (!nethernet_http_text_equal_ignoring_case(encoding, READER_VALUE_CHUNKED)) {
            return NETHERNET_STATUS_MALFORMED;
        }

        reader->progress.position = reader->progress.head_size;
        reader->progress.framing = NETHERNET_HTTP_FRAMING_CHUNKED;

        return NETHERNET_STATUS_OK;
    }

    if (length.data != NULL) {
        if (!nethernet_decimal_parse_u64(length.data, length.size, reader->limit, &reader->progress.content_length)) {
            return length.size > 0 && length.data[0] >= '0' && length.data[0] <= '9'
                       ? NETHERNET_STATUS_MESSAGE_TOO_LARGE
                       : NETHERNET_STATUS_MALFORMED;
        }

        reader->progress.framing = NETHERNET_HTTP_FRAMING_LENGTH;

        return NETHERNET_STATUS_OK;
    }

    const bool bodiless = reader->kind == NETHERNET_HTTP_READ_REQUEST || message->status < 200 ||
                          message->status == NETHERNET_HTTP_NO_CONTENT ||
                          message->status == NETHERNET_HTTP_NOT_MODIFIED;
    reader->progress.framing = NETHERNET_HTTP_FRAMING_LENGTH;
    reader->progress.content_length = 0;
    reader->until_close = !bodiless;

    return NETHERNET_STATUS_OK;
}

/* Points the message at its body; the head is read again because the buffer may have moved while the body came. */
static nethernet_status reader_complete(nethernet_http_reader *reader)
{
    const nethernet_status status = reader_parse_head(reader);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    reader->message.body = reader->buffer + reader->progress.head_size;

    if (reader->until_close) {
        reader->message.body_size = reader->size - reader->progress.head_size;
    } else if (reader->progress.framing == NETHERNET_HTTP_FRAMING_LENGTH) {
        reader->message.body_size = nethernet_size_from_u64(reader->progress.content_length);
    } else {
        reader->message.body_size = reader->progress.decoded;
    }

    reader->complete = true;

    return NETHERNET_STATUS_OK;
}

static nethernet_status reader_parse(nethernet_http_reader *reader)
{
    const nethernet_http_reader_progress *progress = &reader->progress;
    nethernet_status status = NETHERNET_STATUS_OK;

    if (progress->head_size == 0) {
        reader_locate_head(reader);

        if (progress->head_size == 0) {
            return NETHERNET_STATUS_OK;
        }

        status = reader_parse_head(reader);

        if (status == NETHERNET_STATUS_OK) {
            status = reader_choose_framing(reader);
        }
    }

    if (status != NETHERNET_STATUS_OK || reader->until_close) {
        return status;
    }

    if (progress->framing == NETHERNET_HTTP_FRAMING_LENGTH) {
        reader->complete = reader->size - progress->head_size >= progress->content_length;
    } else {
        status = reader_decode_chunks(reader);
    }

    return status == NETHERNET_STATUS_OK && reader->complete ? reader_complete(reader) : status;
}

nethernet_status nethernet_http_reader_feed(nethernet_http_reader *reader, const uint8_t *data, const size_t size)
{
    if (reader->complete) {
        return NETHERNET_STATUS_OK;
    }

    const nethernet_status status = reader_append(reader, data, size);

    if (status != NETHERNET_STATUS_OK || reader->until_close) {
        return status;
    }

    return reader_parse(reader);
}

nethernet_status nethernet_http_reader_finish(nethernet_http_reader *reader)
{
    if (reader->complete) {
        return NETHERNET_STATUS_OK;
    }

    if (!reader->until_close) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return reader_complete(reader);
}

const nethernet_http_message *nethernet_http_reader_message(const nethernet_http_reader *reader)
{
    return reader->complete ? &reader->message : NULL;
}
