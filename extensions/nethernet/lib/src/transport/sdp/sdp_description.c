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
 * @file sdp_description.c
 * @brief Session descriptions of NetherNet offers and answers.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sdp/sdp_description.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"
#include "core/encoding/text_builder.h"
#include "transport/sdp/sdp_candidate.h"

#define DESCRIPTION_VALUE_ACTPASS              "actpass"
#define DESCRIPTION_VALUE_ACTIVE               "active"
#define DESCRIPTION_VALUE_PASSIVE              "passive"
#define DESCRIPTION_ATTRIBUTE_ICE_UFRAG        "ice-ufrag:"
#define DESCRIPTION_ATTRIBUTE_ICE_PWD          "ice-pwd:"
#define DESCRIPTION_ATTRIBUTE_FINGERPRINT      "fingerprint:"
#define DESCRIPTION_ATTRIBUTE_SETUP            "setup:"
#define DESCRIPTION_ATTRIBUTE_MID              "mid:"
#define DESCRIPTION_ATTRIBUTE_SCTP_PORT        "sctp-port:"
#define DESCRIPTION_ATTRIBUTE_MAX_MESSAGE_SIZE "max-message-size:"
#define DESCRIPTION_ATTRIBUTE_IDENTITY         "identity:"
#define DESCRIPTION_VALUE_ICE_LITE             "ice-lite"
#define DESCRIPTION_LINE_VERSION               "v=0"
#define DESCRIPTION_LINE_ORIGIN                "o="
#define DESCRIPTION_VALUE_WEBRTC_DATACHANNEL   "webrtc-datachannel"
#define DESCRIPTION_LINE_APPLICATION           "m=application "
#define DESCRIPTION_LINE_BUNDLE                "a=group:BUNDLE "
#define DESCRIPTION_LINE_IDENTITY              NETHERNET_SDP_LINE_ATTRIBUTE DESCRIPTION_ATTRIBUTE_IDENTITY
#define DESCRIPTION_LINE_ICE_UFRAG             NETHERNET_SDP_LINE_ATTRIBUTE DESCRIPTION_ATTRIBUTE_ICE_UFRAG
#define DESCRIPTION_LINE_ICE_PWD               NETHERNET_SDP_LINE_ATTRIBUTE DESCRIPTION_ATTRIBUTE_ICE_PWD
#define DESCRIPTION_LINE_SETUP                 NETHERNET_SDP_LINE_ATTRIBUTE DESCRIPTION_ATTRIBUTE_SETUP
#define DESCRIPTION_LINE_MID                   NETHERNET_SDP_LINE_ATTRIBUTE DESCRIPTION_ATTRIBUTE_MID

/* Fixed text of a local description, in the order libwebrtc writes it. */
#define DESCRIPTION_SESSION_START     DESCRIPTION_LINE_VERSION DESCRIPTION_LINE_END DESCRIPTION_LINE_ORIGIN "- "
#define DESCRIPTION_SESSION_REST      " 2 IN IP4 127.0.0.1\r\ns=-\r\nt=0 0\r\n"
#define DESCRIPTION_FINGERPRINT_START "a=msid-semantic: WMS\r\na=fingerprint:sha-256 "
#define DESCRIPTION_MEDIA_SECTION                                                                                      \
    DESCRIPTION_LINE_APPLICATION "9 UDP/DTLS/SCTP " DESCRIPTION_VALUE_WEBRTC_DATACHANNEL "\r\nc=IN IP4 0.0.0.0\r\n"
#define DESCRIPTION_TRICKLE_OPTION    "a=ice-options:trickle\r\n"
#define DESCRIPTION_SCTP_START        "a=sctp-port:5000\r\na=max-message-size:"
#define DESCRIPTION_LINE_END          "\r\n"
#define DESCRIPTION_HASH_LOWER        "sha-256 "
#define DESCRIPTION_HASH_UPPER        "SHA-256 "

static bool description_starts_with(const nethernet_text_view line, const char *prefix, nethernet_text_view *out_rest)
{
    const size_t size = nethernet_bounded_length(prefix, NETHERNET_TEXT_LIMIT);

    if (line.size < size || memcmp(line.data, prefix, size) != 0) {
        return false;
    }

    *out_rest = (nethernet_text_view){.data = line.data + size, .size = line.size - size};

    return true;
}

static int description_hex_value(const char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }

    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }

    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }

    return -1;
}

static bool description_parse_fingerprint(const nethernet_text_view value, uint8_t out[NETHERNET_SHA256_SIZE])
{
    nethernet_text_view hex;

    if (!description_starts_with(value, DESCRIPTION_HASH_LOWER, &hex) &&
        !description_starts_with(value, DESCRIPTION_HASH_UPPER, &hex)) {
        return false;
    }

    if (hex.size != (NETHERNET_SHA256_SIZE * 3) - 1) {
        return false;
    }

    for (size_t index = 0; index < NETHERNET_SHA256_SIZE; ++index) {
        const int high = description_hex_value(hex.data[index * 3]);
        const int low = description_hex_value(hex.data[(index * 3) + 1]);

        if (high < 0 || low < 0 || (index + 1 < NETHERNET_SHA256_SIZE && hex.data[(index * 3) + 2] != ':')) {
            return false;
        }

        out[index] = (uint8_t)(((unsigned)high << 4) | (unsigned)low);
    }

    return true;
}

static nethernet_sdp_setup description_parse_setup(const nethernet_text_view value)
{
    if (nethernet_text_view_equals(value, DESCRIPTION_VALUE_ACTPASS)) {
        return NETHERNET_SDP_SETUP_ACTPASS;
    }

    if (nethernet_text_view_equals(value, DESCRIPTION_VALUE_ACTIVE)) {
        return NETHERNET_SDP_SETUP_ACTIVE;
    }

    return nethernet_text_view_equals(value, DESCRIPTION_VALUE_PASSIVE) ? NETHERNET_SDP_SETUP_PASSIVE
                                                                        : NETHERNET_SDP_SETUP_NONE;
}

static bool description_parse_number(const nethernet_text_view value, const uint64_t limit, uint64_t *out)
{
    size_t digits = 0;

    while (digits < value.size && value.data[digits] >= '0' && value.data[digits] <= '9') {
        ++digits;
    }

    return nethernet_decimal_parse_u64(value.data, digits, limit, out);
}

static void description_parse_origin(const nethernet_text_view value, nethernet_sdp_description *out)
{
    size_t index = 0;

    while (index < value.size && value.data[index] != ' ') {
        ++index;
    }

    uint64_t session = 0;

    if (index < value.size &&
        description_parse_number((nethernet_text_view){.data = value.data + index + 1, .size = value.size - index - 1},
                                 UINT64_MAX, &session)) {
        out->session_id = session;
    }
}

static void description_parse_attribute(const nethernet_text_view attribute, nethernet_sdp_description *out)
{
    nethernet_text_view value;
    uint64_t number = 0;

    if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_ICE_UFRAG, &value)) {
        out->ice_ufrag = value;
    } else if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_ICE_PWD, &value)) {
        out->ice_password = value;
    } else if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_FINGERPRINT, &value)) {
        out->has_fingerprint = out->has_fingerprint || description_parse_fingerprint(value, out->fingerprint);
    } else if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_SETUP, &value)) {
        out->setup = description_parse_setup(value);
    } else if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_MID, &value)) {
        out->mid = value;
    } else if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_SCTP_PORT, &value)) {
        if (description_parse_number(value, UINT16_MAX, &number)) {
            out->sctp_port = (uint16_t)number;
        }
    } else if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_MAX_MESSAGE_SIZE, &value)) {
        if (description_parse_number(value, UINT32_MAX, &number)) {
            out->max_message_size = (uint32_t)number;
        }
    } else if (description_starts_with(attribute, DESCRIPTION_ATTRIBUTE_IDENTITY, &value)) {
        out->identity = value;
    } else if (description_starts_with(attribute, NETHERNET_SDP_ATTRIBUTE_CANDIDATE, &value)) {
        if (out->candidate_count < NETHERNET_SDP_CANDIDATE_LIMIT) {
            out->candidates[out->candidate_count++] = attribute;
        }
    } else if (nethernet_text_view_equals(attribute, DESCRIPTION_VALUE_ICE_LITE)) {
        out->ice_lite = true;
    }
}

static void description_parse_line(const nethernet_text_view line, nethernet_sdp_description *out, bool *out_version)
{
    nethernet_text_view rest;

    if (nethernet_text_view_equals(line, DESCRIPTION_LINE_VERSION)) {
        *out_version = true;
    } else if (description_starts_with(line, DESCRIPTION_LINE_ORIGIN, &rest)) {
        description_parse_origin(rest, out);
    } else if (description_starts_with(line, DESCRIPTION_LINE_APPLICATION, &rest)) {
        static const char protocol[] = DESCRIPTION_VALUE_WEBRTC_DATACHANNEL;
        const size_t size = sizeof(protocol) - 1;
        out->data_channel = rest.size >= size && memcmp(rest.data + rest.size - size, protocol, size) == 0;
    } else if (description_starts_with(line, NETHERNET_SDP_LINE_ATTRIBUTE, &rest)) {
        description_parse_attribute(rest, out);
    }
}

nethernet_status nethernet_sdp_description_parse(const char *text, const size_t size, nethernet_sdp_description *out)
{
    if (text == NULL) {
        return NETHERNET_STATUS_MALFORMED;
    }

    *out = (nethernet_sdp_description){
        .sctp_port = NETHERNET_SDP_DEFAULT_SCTP_PORT,
        .max_message_size = NETHERNET_SDP_DEFAULT_MESSAGE_SIZE,
    };
    bool version = false;
    size_t start = 0;

    while (start < size) {
        size_t end = start;

        while (end < size && text[end] != '\n') {
            ++end;
        }

        size_t length = end - start;

        if (length > 0 && text[start + length - 1] == '\r') {
            --length;
        }

        description_parse_line((nethernet_text_view){.data = text + start, .size = length}, out, &version);
        start = end + 1;
    }

    if (!version || !out->data_channel || out->ice_ufrag.size == 0 || out->ice_password.size == 0 ||
        !out->has_fingerprint) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}

static const char *description_setup_name(const nethernet_sdp_setup setup)
{
    switch (setup) {
    case NETHERNET_SDP_SETUP_ACTIVE:
        return DESCRIPTION_VALUE_ACTIVE;
    case NETHERNET_SDP_SETUP_PASSIVE:
        return DESCRIPTION_VALUE_PASSIVE;
    default:
        return DESCRIPTION_VALUE_ACTPASS;
    }
}

static void description_append_line(nethernet_text_builder *builder, const char *prefix, const char *value)
{
    nethernet_text_builder_append_string(builder, prefix);
    nethernet_text_builder_append_string(builder, value);
    nethernet_text_builder_append_string(builder, DESCRIPTION_LINE_END);
}

static nethernet_status description_write_candidates(const nethernet_sdp_local_description *local,
                                                     nethernet_text_builder *builder)
{
    for (size_t index = 0; index < local->candidate_count; ++index) {
        char line[160];
        char foundation[24];
        size_t size = 0;
        foundation[nethernet_decimal_format_u64(index + 1, foundation, sizeof(foundation) - 1)] = '\0';
        const nethernet_status status =
            nethernet_sdp_candidate_format(&local->candidates[index], foundation, line, sizeof(line), &size);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }

        nethernet_text_builder_append_string(builder, NETHERNET_SDP_LINE_ATTRIBUTE);
        nethernet_text_builder_append(builder, line, size);
        nethernet_text_builder_append_string(builder, DESCRIPTION_LINE_END);
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_sdp_description_write(const nethernet_sdp_local_description *local, char *buffer,
                                                 const size_t capacity, size_t *out_size)
{
    if (local == NULL || out_size == NULL || local->credentials == NULL || local->fingerprint == NULL ||
        local->mid == NULL || (local->candidates == NULL && local->candidate_count > 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, buffer, capacity);
    nethernet_text_builder_append_string(&builder, DESCRIPTION_SESSION_START);
    nethernet_text_builder_append_decimal(&builder, local->session_id);
    nethernet_text_builder_append_string(&builder, DESCRIPTION_SESSION_REST);
    description_append_line(&builder, DESCRIPTION_LINE_BUNDLE, local->mid);
    nethernet_text_builder_append_string(&builder, DESCRIPTION_FINGERPRINT_START);
    nethernet_text_builder_append_hex(&builder, local->fingerprint, NETHERNET_SHA256_SIZE, ':');
    nethernet_text_builder_append_string(&builder, DESCRIPTION_LINE_END);

    if (local->identity != NULL) {
        description_append_line(&builder, DESCRIPTION_LINE_IDENTITY, local->identity);
    }

    nethernet_text_builder_append_string(&builder, DESCRIPTION_MEDIA_SECTION);
    const nethernet_status status = description_write_candidates(local, &builder);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    description_append_line(&builder, DESCRIPTION_LINE_ICE_UFRAG, local->credentials->ufrag);
    description_append_line(&builder, DESCRIPTION_LINE_ICE_PWD, local->credentials->password);

    if (local->trickle) {
        nethernet_text_builder_append_string(&builder, DESCRIPTION_TRICKLE_OPTION);
    }

    description_append_line(&builder, DESCRIPTION_LINE_SETUP, description_setup_name(local->setup));
    description_append_line(&builder, DESCRIPTION_LINE_MID, local->mid);
    nethernet_text_builder_append_string(&builder, DESCRIPTION_SCTP_START);
    nethernet_text_builder_append_decimal(&builder, local->max_message_size);
    nethernet_text_builder_append_string(&builder, DESCRIPTION_LINE_END);
    *out_size = builder.size;

    return nethernet_text_builder_finish(&builder) ? NETHERNET_STATUS_OK : NETHERNET_STATUS_BUFFER_TOO_SMALL;
}
