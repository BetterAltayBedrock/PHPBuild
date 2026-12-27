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
 * @file websocket_handshake.c
 * @brief WebSocket opening handshake: the client request and the check of the server response.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/websocket/websocket_handshake.h"

#include <string.h>

#include "core/encoding/base64.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/text_view.h"
#include "security/crypto/digest.h"
#include "security/crypto/random.h"
#include "web/http/http_message.h"
#include "web/http/http_names.h"

#define WEBSOCKET_GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

#define WEBSOCKET_HEADER_SEC_WEBSOCKET_PROTOCOL "Sec-WebSocket-Protocol: "
#define WEBSOCKET_HEADER_UPGRADE                "upgrade"
#define WEBSOCKET_VALUE_WEBSOCKET               "websocket"
#define WEBSOCKET_HEADER_SEC_WEBSOCKET_ACCEPT   "sec-websocket-accept"

/* Fixed text of the opening handshake. */
#define WEBSOCKET_REQUEST_LINE_START NETHERNET_HTTP_METHOD_GET " "
#define WEBSOCKET_STATUS_LINE_START  NETHERNET_HTTP_VERSION " "
#define WEBSOCKET_UPGRADE_HEADERS                                                                                      \
    "\r\nUser-Agent: " NETHERNET_HTTP_AGENT                                                                            \
    "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: "

void nethernet_websocket_handshake_write(nethernet_text_builder *builder, const char *host, const char *target,
                                         const char *key, const char *subprotocol, const char *headers)
{
    nethernet_text_builder_append_string(builder, WEBSOCKET_REQUEST_LINE_START);
    nethernet_text_builder_append_string(builder, target);
    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_REQUEST_LINE_END);
    nethernet_text_builder_append_string(builder, host);
    nethernet_text_builder_append_string(builder, WEBSOCKET_UPGRADE_HEADERS);
    nethernet_text_builder_append_string(builder, key);
    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);

    if (subprotocol != NULL) {
        nethernet_text_builder_append_string(builder, WEBSOCKET_HEADER_SEC_WEBSOCKET_PROTOCOL);
        nethernet_text_builder_append_string(builder, subprotocol);
        nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);
    }

    if (headers != NULL) {
        nethernet_text_builder_append_string(builder, headers);
    }

    nethernet_text_builder_append_string(builder, NETHERNET_HTTP_LINE_END);
}

nethernet_status nethernet_websocket_handshake_key(char out[NETHERNET_WEBSOCKET_KEY_SIZE + 1])
{
    uint8_t random[16];
    const nethernet_status status = nethernet_random_fill(random, sizeof(random));

    if (status == NETHERNET_STATUS_OK) {
        out[nethernet_base64_encode(random, sizeof(random), NETHERNET_BASE64_STANDARD, out,
                                    NETHERNET_WEBSOCKET_KEY_SIZE + 1)] =
            '\0';
    }

    return status;
}

static bool handshake_lower_equals(const nethernet_text_view text, const char *expected)
{
    const size_t size = nethernet_bounded_length(expected, NETHERNET_TEXT_LIMIT);

    if (text.size != size) {
        return false;
    }

    for (size_t index = 0; index < size; ++index) {
        char character = text.data[index];

        if (character >= 'A' && character <= 'Z') {
            character = (char)(character - 'A' + 'a');
        }

        if (character != expected[index]) {
            return false;
        }
    }

    return true;
}

/* Finds the value of a header, without the surrounding spaces. */
static bool handshake_header(const char *head, const size_t size, const char *name, nethernet_text_view *out)
{
    const size_t name_size = nethernet_bounded_length(name, NETHERNET_TEXT_LIMIT);
    size_t line = 0;

    while (line < size) {
        const char *end = memchr(head + line, '\n', size - line);
        const size_t line_size = end != NULL ? (size_t)(end - (head + line)) : size - line;
        nethernet_text_view text = {.data = head + line, .size = line_size};

        if (text.size > 0 && text.data[text.size - 1] == '\r') {
            --text.size;
        }

        if (text.size > name_size && text.data[name_size] == ':' &&
            handshake_lower_equals((nethernet_text_view){.data = text.data, .size = name_size}, name)) {
            size_t start = name_size + 1;

            while (start < text.size && (text.data[start] == ' ' || text.data[start] == '\t')) {
                ++start;
            }

            size_t stop = text.size;

            while (stop > start && (text.data[stop - 1] == ' ' || text.data[stop - 1] == '\t')) {
                --stop;
            }

            *out = (nethernet_text_view){.data = text.data + start, .size = stop - start};

            return true;
        }

        line += line_size + 1;
    }

    return false;
}

nethernet_status nethernet_websocket_handshake_check(const char *head, const size_t size, const char *key,
                                                     int *out_status)
{
    *out_status = 0;

    const size_t start = NETHERNET_LITERAL_LENGTH(WEBSOCKET_STATUS_LINE_START);

    if (size < start + 3 || memcmp(head, WEBSOCKET_STATUS_LINE_START, start) != 0) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const char *digits = head + start;

    if (digits[0] < '1' || digits[0] > '5' || digits[1] < '0' || digits[1] > '9' || digits[2] < '0' ||
        digits[2] > '9') {
        return NETHERNET_STATUS_MALFORMED;
    }

    *out_status = ((digits[0] - '0') * 100) + ((digits[1] - '0') * 10) + (digits[2] - '0');

    if (*out_status != NETHERNET_HTTP_SWITCHING_PROTOCOLS) {
        return NETHERNET_STATUS_SIGNALING_FAILED;
    }

    char joined[NETHERNET_WEBSOCKET_KEY_SIZE + sizeof(WEBSOCKET_GUID)];
    uint8_t digest[NETHERNET_SHA1_SIZE];
    char expected[32];
    nethernet_text_view upgrade;
    nethernet_text_view accept;
    memcpy(joined, key, NETHERNET_WEBSOCKET_KEY_SIZE);
    memcpy(joined + NETHERNET_WEBSOCKET_KEY_SIZE, WEBSOCKET_GUID, sizeof(WEBSOCKET_GUID) - 1);

    if (nethernet_digest_sha1(joined, sizeof(joined) - 1, digest) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    const size_t expected_size =
        nethernet_base64_encode(digest, sizeof(digest), NETHERNET_BASE64_STANDARD, expected, sizeof(expected));

    if (!handshake_header(head, size, WEBSOCKET_HEADER_UPGRADE, &upgrade) ||
        !handshake_lower_equals(upgrade, WEBSOCKET_VALUE_WEBSOCKET) ||
        !handshake_header(head, size, WEBSOCKET_HEADER_SEC_WEBSOCKET_ACCEPT, &accept) || accept.size != expected_size ||
        memcmp(accept.data, expected, expected_size) != 0) {
        return NETHERNET_STATUS_SIGNALING_FAILED;
    }

    return NETHERNET_STATUS_OK;
}
