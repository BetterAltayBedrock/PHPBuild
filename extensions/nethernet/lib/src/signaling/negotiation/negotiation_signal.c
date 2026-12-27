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
 * @file negotiation_signal.c
 * @brief NetherNet negotiation signals.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/negotiation/negotiation_signal.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"

#define SIGNAL_VALUE_CONNECTREQUEST  "CONNECTREQUEST"
#define SIGNAL_VALUE_CONNECTRESPONSE "CONNECTRESPONSE"
#define SIGNAL_VALUE_CANDIDATEADD    "CANDIDATEADD"
#define SIGNAL_VALUE_CONNECTERROR    "CONNECTERROR"
#define SIGNAL_VALUE_UNKNOWN         "UNKNOWN"

static const char *const negotiation_keywords[NETHERNET_NEGOTIATION_KIND_COUNT] = {
    SIGNAL_VALUE_CONNECTREQUEST,
    SIGNAL_VALUE_CONNECTRESPONSE,
    SIGNAL_VALUE_CANDIDATEADD,
    SIGNAL_VALUE_CONNECTERROR,
};

static size_t negotiation_token_end(const char *text, const size_t size, size_t start)
{
    while (start < size && text[start] != ' ') {
        ++start;
    }

    return start;
}

const char *nethernet_negotiation_kind_name(const nethernet_negotiation_kind kind)
{
    return (unsigned)kind < NETHERNET_NEGOTIATION_KIND_COUNT ? negotiation_keywords[kind] : SIGNAL_VALUE_UNKNOWN;
}

nethernet_status nethernet_negotiation_signal_parse(const char *text, const size_t size,
                                                    nethernet_negotiation_signal *out)
{
    if (text == NULL) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t keyword_end = negotiation_token_end(text, size, 0);
    int kind = -1;

    for (int index = 0; index < NETHERNET_NEGOTIATION_KIND_COUNT; ++index) {
        const char *keyword = negotiation_keywords[index];

        if (nethernet_bounded_length(keyword, NETHERNET_TEXT_LIMIT) == keyword_end &&
            memcmp(keyword, text, keyword_end) == 0) {
            kind = index;
        }
    }

    if (kind < 0 || keyword_end == size) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t id_start = keyword_end + 1;
    const size_t id_end = negotiation_token_end(text, size, id_start);
    uint64_t connection_id = 0;

    if (!nethernet_decimal_parse_u64(text + id_start, id_end - id_start, UINT64_MAX, &connection_id)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t data_start = id_end < size ? id_end + 1 : size;
    *out = (nethernet_negotiation_signal){
        .kind = (nethernet_negotiation_kind)kind,
        .connection_id = connection_id,
        .data = text + data_start,
        .data_size = size - data_start,
    };

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_negotiation_signal_format(const nethernet_negotiation_signal *signal, char *buffer,
                                                     const size_t capacity, size_t *out_size)
{
    if (signal == NULL || out_size == NULL || (unsigned)signal->kind >= NETHERNET_NEGOTIATION_KIND_COUNT ||
        (signal->data == NULL && signal->data_size != 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    char digits[24];
    const size_t digit_count = nethernet_decimal_format_u64(signal->connection_id, digits, sizeof(digits));
    const char *keyword = negotiation_keywords[signal->kind];
    const size_t keyword_size = nethernet_bounded_length(keyword, NETHERNET_TEXT_LIMIT);
    const size_t needed = keyword_size + 1 + digit_count + 1 + signal->data_size;
    *out_size = needed;

    if (buffer == NULL || capacity < needed) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    memcpy(buffer, keyword, keyword_size);
    buffer[keyword_size] = ' ';
    memcpy(buffer + keyword_size + 1, digits, digit_count);
    buffer[keyword_size + 1 + digit_count] = ' ';

    if (signal->data_size > 0) {
        memcpy(buffer + keyword_size + digit_count + 2, signal->data, signal->data_size);
    }

    return NETHERNET_STATUS_OK;
}
