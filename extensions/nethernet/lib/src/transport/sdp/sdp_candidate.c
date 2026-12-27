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
 * @file sdp_candidate.c
 * @brief ICE candidate attributes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sdp/sdp_candidate.h"

#include <string.h>

#include "core/address/ipv4_text.h"
#include "core/address/ipv6_text.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"
#include "core/encoding/text_builder.h"
#include "core/encoding/text_view.h"

#define CANDIDATE_VALUE_HOST  "host"
#define CANDIDATE_VALUE_SRFLX "srflx"
#define CANDIDATE_VALUE_PRFLX "prflx"
#define CANDIDATE_VALUE_RELAY "relay"
#define CANDIDATE_VALUE_UDP   "udp"
#define CANDIDATE_VALUE_TYP   "typ"

/* Pieces of a written candidate, with the spaces that separate them from their values. */
#define CANDIDATE_TEXT_COMPONENT    " 1 " CANDIDATE_VALUE_UDP " "
#define CANDIDATE_TEXT_TYPE         " " CANDIDATE_VALUE_TYP " "
#define CANDIDATE_TEXT_RELATED      " raddr 0.0.0.0 rport 0"
#define CANDIDATE_TEXT_UFRAG        " generation 0 ufrag "
#define CANDIDATE_TEXT_NETWORK      " network-id "
#define CANDIDATE_TEXT_NETWORK_COST " network-cost 0"

enum { candidate_field_count = 8 };

static size_t candidate_split(const char *text, const size_t size, nethernet_text_view *fields, const size_t limit)
{
    size_t count = 0;
    size_t index = 0;

    while (index < size && count < limit) {
        while (index < size && text[index] == ' ') {
            ++index;
        }

        const size_t start = index;

        while (index < size && text[index] != ' ' && text[index] != '\r' && text[index] != '\n') {
            ++index;
        }

        if (index > start) {
            fields[count++] = (nethernet_text_view){.data = text + start, .size = index - start};
        }

        if (index < size && (text[index] == '\r' || text[index] == '\n')) {
            break;
        }
    }

    return count;
}

static bool candidate_equal_ignoring_case(const nethernet_text_view view, const char *text)
{
    const size_t size = nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT);

    if (view.size != size) {
        return false;
    }

    for (size_t index = 0; index < size; ++index) {
        char character = view.data[index];

        if (character >= 'A' && character <= 'Z') {
            character = (char)(character - 'A' + 'a');
        }

        if (character != text[index]) {
            return false;
        }
    }

    return true;
}

static bool candidate_parse_type(const nethernet_text_view view, nethernet_ice_candidate_type *out)
{
    static const char *const names[] = {
        CANDIDATE_VALUE_HOST,
        CANDIDATE_VALUE_SRFLX,
        CANDIDATE_VALUE_PRFLX,
        CANDIDATE_VALUE_RELAY,
    };

    for (size_t index = 0; index < sizeof(names) / sizeof(names[0]); ++index) {
        if (nethernet_text_view_equals(view, names[index])) {
            *out = (nethernet_ice_candidate_type)index;

            return true;
        }
    }

    return false;
}

static bool candidate_parse_address(const nethernet_text_view view, const uint64_t port, nethernet_address *out)
{
    *out = (nethernet_address){.port = (uint16_t)port};

    if (nethernet_ipv4_text_parse(view.data, view.size, out->ip)) {
        out->family = NETHERNET_ADDRESS_IPV4;

        return true;
    }

    if (nethernet_ipv6_text_parse(view.data, view.size, out->ip)) {
        out->family = NETHERNET_ADDRESS_IPV6;

        return true;
    }

    return false;
}

nethernet_status nethernet_sdp_candidate_parse(const char *text, size_t size, nethernet_ice_candidate *out)
{
    static const char attribute_prefix[] = NETHERNET_SDP_LINE_ATTRIBUTE;
    static const char candidate_prefix[] = NETHERNET_SDP_ATTRIBUTE_CANDIDATE;

    if (text == NULL) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (size >= 2 && memcmp(text, attribute_prefix, 2) == 0) {
        text += 2;
        size -= 2;
    }

    if (size >= sizeof(candidate_prefix) - 1 && memcmp(text, candidate_prefix, sizeof(candidate_prefix) - 1) == 0) {
        text += sizeof(candidate_prefix) - 1;
        size -= sizeof(candidate_prefix) - 1;
    }

    nethernet_text_view fields[candidate_field_count];
    uint64_t component = 0;
    uint64_t priority = 0;
    uint64_t port = 0;

    if (candidate_split(text, size, fields, candidate_field_count) != candidate_field_count ||
        !nethernet_decimal_parse_u64(fields[1].data, fields[1].size, UINT16_MAX, &component) || component != 1 ||
        !candidate_equal_ignoring_case(fields[2], CANDIDATE_VALUE_UDP) ||
        !nethernet_decimal_parse_u64(fields[3].data, fields[3].size, UINT32_MAX, &priority) ||
        !nethernet_decimal_parse_u64(fields[5].data, fields[5].size, UINT16_MAX, &port) || port == 0 ||
        !nethernet_text_view_equals(fields[6], CANDIDATE_VALUE_TYP) || !candidate_parse_type(fields[7], &out->type) ||
        !candidate_parse_address(fields[4], port, &out->address)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    out->priority = (uint32_t)priority;

    return NETHERNET_STATUS_OK;
}

static nethernet_status candidate_append(nethernet_text_builder *builder, const nethernet_ice_candidate *candidate,
                                         const char *foundation)
{
    static const char *const names[] = {
        CANDIDATE_VALUE_HOST,
        CANDIDATE_VALUE_SRFLX,
        CANDIDATE_VALUE_PRFLX,
        CANDIDATE_VALUE_RELAY,
    };
    char ip[48];
    size_t ip_size = 0;

    if ((unsigned)candidate->type > NETHERNET_ICE_CANDIDATE_RELAYED) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (candidate->address.family == NETHERNET_ADDRESS_IPV4) {
        ip_size = nethernet_ipv4_text_format(candidate->address.ip, ip, sizeof(ip));
    } else if (candidate->address.family == NETHERNET_ADDRESS_IPV6) {
        ip_size = nethernet_ipv6_text_format(candidate->address.ip, ip, sizeof(ip));
    }

    if (ip_size == 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_text_builder_append_string(builder, NETHERNET_SDP_ATTRIBUTE_CANDIDATE);
    nethernet_text_builder_append_string(builder, foundation);
    nethernet_text_builder_append_string(builder, CANDIDATE_TEXT_COMPONENT);
    nethernet_text_builder_append_decimal(builder, candidate->priority);
    nethernet_text_builder_append_string(builder, " ");
    nethernet_text_builder_append(builder, ip, ip_size);
    nethernet_text_builder_append_string(builder, " ");
    nethernet_text_builder_append_decimal(builder, candidate->address.port);
    nethernet_text_builder_append_string(builder, CANDIDATE_TEXT_TYPE);
    nethernet_text_builder_append_string(builder, names[candidate->type]);

    if (candidate->type != NETHERNET_ICE_CANDIDATE_HOST) {
        nethernet_text_builder_append_string(builder, CANDIDATE_TEXT_RELATED);
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_sdp_candidate_format(const nethernet_ice_candidate *candidate, const char *foundation,
                                                char *buffer, const size_t capacity, size_t *out_size)
{
    if (candidate == NULL || foundation == NULL || out_size == NULL || foundation[0] == '\0' ||
        nethernet_bounded_length(foundation, NETHERNET_TEXT_LIMIT) > 32) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, buffer, capacity);
    const nethernet_status status = candidate_append(&builder, candidate, foundation);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    *out_size = builder.size;

    return nethernet_text_builder_finish(&builder) ? NETHERNET_STATUS_OK : NETHERNET_STATUS_BUFFER_TOO_SMALL;
}

nethernet_status nethernet_sdp_candidate_format_signal(const nethernet_ice_candidate *candidate, const uint32_t number,
                                                       const char *ufrag, char *buffer, const size_t capacity,
                                                       size_t *out_size)
{
    char foundation[24];
    nethernet_text_builder builder;
    foundation[nethernet_decimal_format_u64(number, foundation, sizeof(foundation) - 1)] = '\0';
    nethernet_text_builder_init(&builder, buffer, capacity);
    const nethernet_status status = candidate_append(&builder, candidate, foundation);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_text_builder_append_string(&builder, CANDIDATE_TEXT_UFRAG);
    nethernet_text_builder_append_string(&builder, ufrag);
    nethernet_text_builder_append_string(&builder, CANDIDATE_TEXT_NETWORK);
    nethernet_text_builder_append_decimal(&builder, number);
    nethernet_text_builder_append_string(&builder, CANDIDATE_TEXT_NETWORK_COST);
    *out_size = builder.size;

    return nethernet_text_builder_finish(&builder) ? NETHERNET_STATUS_OK : NETHERNET_STATUS_BUFFER_TOO_SMALL;
}
