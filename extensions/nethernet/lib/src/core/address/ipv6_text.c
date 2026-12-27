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
 * @file ipv6_text.c
 * @brief IPv6 addresses in text, written in the canonical form of RFC 5952.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/address/ipv6_text.h"

#include <string.h>

#include "core/address/ipv4_text.h"
#include "core/encoding/byte_writer.h"

static int ipv6_text_hex_value(const char digit)
{
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }

    if (digit >= 'a' && digit <= 'f') {
        return digit - 'a' + 10;
    }

    if (digit >= 'A' && digit <= 'F') {
        return digit - 'A' + 10;
    }

    return -1;
}

static bool ipv6_text_parse_group(const char *text, const size_t size, uint16_t *out_group)
{
    if (size == 0 || size > 4) {
        return false;
    }

    uint16_t value = 0;

    for (size_t index = 0; index < size; index++) {
        const int digit = ipv6_text_hex_value(text[index]);

        if (digit < 0) {
            return false;
        }

        value = (uint16_t)(((unsigned)value << 4) | (unsigned)digit);
    }

    *out_group = value;

    return true;
}

/* Groups read so far and where "::" was found. */
typedef struct ipv6_text_groups {
    uint16_t groups[8]; /* Parsed groups, in order. */
    int count;          /* Groups parsed. */
    int compression_at; /* Group index of "::", or -1. */
} ipv6_text_groups;

/* An embedded IPv4 address can only form the last 32 bits. */
static bool ipv6_text_parse_tail(ipv6_text_groups *parsed, const char *text, const size_t size)
{
    uint8_t tail[4];

    if (parsed->count > 6 || !nethernet_ipv4_text_parse(text, size, tail)) {
        return false;
    }

    parsed->groups[parsed->count] = (uint16_t)(((unsigned)tail[0] << 8) | (unsigned)tail[1]);
    parsed->groups[parsed->count + 1] = (uint16_t)(((unsigned)tail[2] << 8) | (unsigned)tail[3]);
    parsed->count += 2;

    return true;
}

/* Consumes the separator after a group; a second colon marks the compression. */
static bool ipv6_text_parse_separator(ipv6_text_groups *parsed, const char *text, const size_t size, size_t *position)
{
    if (*position == size) {
        return true;
    }

    if (*position + 1 < size && text[*position + 1] == ':') {
        if (parsed->compression_at >= 0) {
            return false;
        }

        parsed->compression_at = parsed->count;
        *position += 2;

        return true;
    }

    ++*position;

    return *position != size;
}

static bool ipv6_text_parse_groups(ipv6_text_groups *parsed, const char *text, const size_t size, size_t position)
{
    while (position < size) {
        size_t end = position;
        bool dotted = false;

        while (end < size && text[end] != ':') {
            dotted = dotted || text[end] == '.';
            end++;
        }

        if (dotted) {
            return end == size && ipv6_text_parse_tail(parsed, text + position, end - position);
        }

        if (parsed->count == 8 ||
            !ipv6_text_parse_group(text + position, end - position, &parsed->groups[parsed->count])) {
            return false;
        }

        parsed->count++;
        position = end;

        if (!ipv6_text_parse_separator(parsed, text, size, &position)) {
            return false;
        }
    }

    return true;
}

/* Places the groups around the zeros that "::" stands for; it stands for at least one group. */
static bool ipv6_text_expand(const ipv6_text_groups *parsed, uint16_t expanded[8])
{
    if (parsed->compression_at < 0) {
        if (parsed->count != 8) {
            return false;
        }

        memcpy(expanded, parsed->groups, sizeof(parsed->groups));

        return true;
    }

    if (parsed->count >= 8) {
        return false;
    }

    const int tail_count = parsed->count - parsed->compression_at;

    for (int index = 0; index < parsed->compression_at; index++) {
        expanded[index] = parsed->groups[index];
    }

    for (int index = 0; index < tail_count; index++) {
        expanded[8 - tail_count + index] = parsed->groups[parsed->compression_at + index];
    }

    return true;
}

bool nethernet_ipv6_text_parse(const char *text, const size_t size, uint8_t out_ip[16])
{
    ipv6_text_groups parsed = {.groups = {0}, .count = 0, .compression_at = -1};
    size_t position = 0;

    if (size >= 2 && text[0] == ':' && text[1] == ':') {
        parsed.compression_at = 0;
        position = 2;
    } else if (size >= 1 && text[0] == ':') {
        return false;
    }

    uint16_t expanded[8] = {0};

    if (!ipv6_text_parse_groups(&parsed, text, size, position) || !ipv6_text_expand(&parsed, expanded)) {
        return false;
    }

    for (int index = 0; index < 8; index++) {
        out_ip[index * 2] = (uint8_t)(expanded[index] >> 8);
        out_ip[(index * 2) + 1] = (uint8_t)expanded[index];
    }

    return true;
}

static void ipv6_text_write_group(nethernet_byte_writer *writer, const uint16_t group)
{
    static const char hex_digits[] = "0123456789abcdef";
    bool started = false;

    for (int shift = 12; shift >= 0; shift -= 4) {
        const unsigned digit = ((unsigned)group >> (unsigned)shift) & 0xfu;

        if (digit != 0 || started || shift == 0) {
            nethernet_byte_writer_u8(writer, (uint8_t)hex_digits[digit]);
            started = true;
        }
    }
}

static bool ipv6_text_is_ipv4_mapped(const uint8_t ip[16])
{
    static const uint8_t prefix[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff};

    return memcmp(ip, prefix, sizeof(prefix)) == 0;
}

size_t nethernet_ipv6_text_format(const uint8_t ip[16], char *buffer, const size_t capacity)
{
    const bool mapped = ipv6_text_is_ipv4_mapped(ip);
    const int group_total = mapped ? 6 : 8;
    uint16_t groups[8];

    for (int index = 0; index < 8; index++) {
        groups[index] = (uint16_t)(((unsigned)ip[index * 2] << 8) | (unsigned)ip[(index * 2) + 1]);
    }

    /* The first longest run of two or more zero groups is compressed. */
    int best_start = -1;
    int best_length = 1;

    for (int index = 0; index < group_total;) {
        if (groups[index] != 0) {
            index++;

            continue;
        }

        const int start = index;

        while (index < group_total && groups[index] == 0) {
            index++;
        }

        if (index - start > best_length) {
            best_start = start;
            best_length = index - start;
        }
    }

    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, buffer, capacity);

    for (int index = 0; index < group_total;) {
        if (index == best_start) {
            nethernet_byte_writer_bytes(&writer, "::", 2);
            index += best_length;

            continue;
        }

        if (index > 0 && index != best_start + best_length) {
            nethernet_byte_writer_u8(&writer, ':');
        }

        ipv6_text_write_group(&writer, groups[index]);
        index++;
    }

    if (mapped) {
        if (best_start + best_length != group_total) {
            nethernet_byte_writer_u8(&writer, ':');
        }

        char tail[15];
        const size_t tail_length = nethernet_ipv4_text_format(ip + 12, tail, sizeof(tail));
        nethernet_byte_writer_bytes(&writer, tail, tail_length);
    }

    return nethernet_byte_writer_failed(&writer) ? 0 : nethernet_byte_writer_size(&writer);
}
