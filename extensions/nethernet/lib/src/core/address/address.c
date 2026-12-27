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
 * @file address.c
 * @brief Parsing, formatting and comparison of nethernet_address.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/address.h"

#include <string.h>

#include "core/address/ipv4_text.h"
#include "core/address/ipv6_text.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/byte_writer.h"
#include "core/encoding/decimal_text.h"

static size_t address_find(const char *text, const size_t size, const char wanted)
{
    for (size_t index = 0; index < size; index++) {
        if (text[index] == wanted) {
            return index;
        }
    }

    return size;
}

static size_t address_count(const char *text, const size_t size, const char wanted)
{
    size_t count = 0;

    for (size_t index = 0; index < size; index++) {
        count += text[index] == wanted ? 1u : 0u;
    }

    return count;
}

/* Parses "ip" or "ip%zone" where the zone is a decimal interface index. */
static bool address_parse_ipv6_with_zone(const char *text, const size_t size, nethernet_address *address)
{
    const size_t zone_at = address_find(text, size, '%');

    if (zone_at != size) {
        uint64_t zone = 0;

        if (!nethernet_decimal_parse_u64(text + zone_at + 1, size - zone_at - 1, UINT32_MAX, &zone)) {
            return false;
        }

        address->scope_id = (uint32_t)zone;
    }

    return nethernet_ipv6_text_parse(text, zone_at, address->ip);
}

static bool address_parse_port(const char *text, const size_t size, nethernet_address *address)
{
    uint64_t port = 0;

    if (!nethernet_decimal_parse_u64(text, size, UINT16_MAX, &port)) {
        return false;
    }

    address->port = (uint16_t)port;

    return true;
}

nethernet_status nethernet_address_parse(const char *text, nethernet_address *out_address)
{
    if (text == NULL || out_address == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_address address = {.family = NETHERNET_ADDRESS_UNSPECIFIED};
    const size_t size = nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT);

    if (size > 0 && text[0] == '[') {
        const size_t close_at = address_find(text, size, ']');

        if (close_at == size || !address_parse_ipv6_with_zone(text + 1, close_at - 1, &address)) {
            return NETHERNET_STATUS_MALFORMED;
        }

        address.family = NETHERNET_ADDRESS_IPV6;
        const size_t rest = close_at + 1;

        if (rest < size && (text[rest] != ':' || !address_parse_port(text + rest + 1, size - rest - 1, &address))) {
            return NETHERNET_STATUS_MALFORMED;
        }
    } else if (address_count(text, size, ':') >= 2) {
        /* Without brackets an IPv6 address cannot carry a port. */
        if (!address_parse_ipv6_with_zone(text, size, &address)) {
            return NETHERNET_STATUS_MALFORMED;
        }

        address.family = NETHERNET_ADDRESS_IPV6;
    } else {
        const size_t colon_at = address_find(text, size, ':');

        if (!nethernet_ipv4_text_parse(text, colon_at, address.ip)) {
            return NETHERNET_STATUS_MALFORMED;
        }

        address.family = NETHERNET_ADDRESS_IPV4;

        if (colon_at != size && !address_parse_port(text + colon_at + 1, size - colon_at - 1, &address)) {
            return NETHERNET_STATUS_MALFORMED;
        }
    }

    *out_address = address;

    return NETHERNET_STATUS_OK;
}

static void address_write_decimal(nethernet_byte_writer *writer, const uint64_t value)
{
    char digits[20];
    const size_t count = nethernet_decimal_format_u64(value, digits, sizeof(digits));
    nethernet_byte_writer_bytes(writer, digits, count);
}

size_t nethernet_address_format(const nethernet_address *address, char *buffer, const size_t capacity)
{
    if (buffer == NULL || capacity == 0) {
        return 0;
    }

    buffer[0] = '\0';

    if (address == NULL) {
        return 0;
    }

    char text[NETHERNET_ADDRESS_TEXT_CAPACITY];
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, text, sizeof(text));

    if (address->family == NETHERNET_ADDRESS_IPV4) {
        char ip_text[15];
        const size_t length = nethernet_ipv4_text_format(address->ip, ip_text, sizeof(ip_text));
        nethernet_byte_writer_bytes(&writer, ip_text, length);
    } else if (address->family == NETHERNET_ADDRESS_IPV6) {
        char ip_text[45];
        const size_t length = nethernet_ipv6_text_format(address->ip, ip_text, sizeof(ip_text));
        nethernet_byte_writer_u8(&writer, '[');
        nethernet_byte_writer_bytes(&writer, ip_text, length);

        if (address->scope_id != 0) {
            nethernet_byte_writer_u8(&writer, '%');
            address_write_decimal(&writer, address->scope_id);
        }

        nethernet_byte_writer_u8(&writer, ']');
    } else {
        return 0;
    }

    nethernet_byte_writer_u8(&writer, ':');
    address_write_decimal(&writer, address->port);
    const size_t length = nethernet_byte_writer_size(&writer);

    if (nethernet_byte_writer_failed(&writer) || length >= capacity) {
        return 0;
    }

    memcpy(buffer, text, length);
    buffer[length] = '\0';

    return length;
}

bool nethernet_address_equal(const nethernet_address *left, const nethernet_address *right)
{
    if (left == NULL || right == NULL) {
        return left == right;
    }

    if (left->family != right->family || left->port != right->port || left->scope_id != right->scope_id) {
        return false;
    }

    const size_t ip_size = left->family == NETHERNET_ADDRESS_IPV4 ? 4 : 16;

    return memcmp(left->ip, right->ip, ip_size) == 0;
}
