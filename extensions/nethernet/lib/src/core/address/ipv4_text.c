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
 * @file ipv4_text.c
 * @brief IPv4 addresses in dotted-decimal text.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/address/ipv4_text.h"

#include "core/encoding/byte_writer.h"
#include "core/encoding/decimal_text.h"

bool nethernet_ipv4_text_parse(const char *text, const size_t size, uint8_t out_ip[4])
{
    uint8_t ip[4];
    size_t position = 0;

    for (int octet = 0; octet < 4; octet++) {
        const size_t start = position;

        while (position < size && text[position] != '.') {
            position++;
        }

        const size_t length = position - start;
        uint64_t value = 0;

        /* Leading zeros are refused: "010" is octal for some parsers and decimal for others. */
        if (length == 0 || length > 3 || (length > 1 && text[start] == '0') ||
            !nethernet_decimal_parse_u64(text + start, length, 255, &value)) {
            return false;
        }

        ip[octet] = (uint8_t)value;

        if (octet < 3) {
            if (position == size) {
                return false;
            }

            position++;
        }
    }

    if (position != size) {
        return false;
    }

    for (int octet = 0; octet < 4; octet++) {
        out_ip[octet] = ip[octet];
    }

    return true;
}

size_t nethernet_ipv4_text_format(const uint8_t ip[4], char *buffer, const size_t capacity)
{
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, buffer, capacity);

    for (int octet = 0; octet < 4; octet++) {
        if (octet > 0) {
            nethernet_byte_writer_u8(&writer, '.');
        }

        char digits[3];
        const size_t count = nethernet_decimal_format_u64(ip[octet], digits, sizeof(digits));
        nethernet_byte_writer_bytes(&writer, digits, count);
    }

    return nethernet_byte_writer_failed(&writer) ? 0 : nethernet_byte_writer_size(&writer);
}
