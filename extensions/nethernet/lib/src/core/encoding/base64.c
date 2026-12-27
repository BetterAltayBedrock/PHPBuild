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
 * @file base64.c
 * @brief Base64 in the standard and URL-safe alphabets.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/base64.h"

static const char base64_standard[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char base64_url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

size_t nethernet_base64_encoded_size(const size_t size, const nethernet_base64_variant variant)
{
    if (variant == NETHERNET_BASE64_STANDARD) {
        return (size + 2) / 3 * 4;
    }

    return (size / 3 * 4) + (size % 3 == 0 ? 0 : (size % 3) + 1);
}

size_t nethernet_base64_encode(const void *data, const size_t size, const nethernet_base64_variant variant, char *out,
                               const size_t capacity)
{
    const uint8_t *bytes = data;
    const char *alphabet = variant == NETHERNET_BASE64_STANDARD ? base64_standard : base64_url;
    const size_t needed = nethernet_base64_encoded_size(size, variant);
    size_t written = 0;

    if (capacity < needed) {
        return 0;
    }

    for (size_t index = 0; index < size; index += 3) {
        const size_t remaining = size - index;
        uint32_t group = (uint32_t)bytes[index] << 16;
        group |= remaining > 1 ? (uint32_t)bytes[index + 1] << 8 : 0;
        group |= remaining > 2 ? (uint32_t)bytes[index + 2] : 0u;
        out[written++] = alphabet[group >> 18 & 63];
        out[written++] = alphabet[group >> 12 & 63];

        if (remaining > 1) {
            out[written++] = alphabet[group >> 6 & 63];
        } else if (variant == NETHERNET_BASE64_STANDARD) {
            out[written++] = '=';
        }

        if (remaining > 2) {
            out[written++] = alphabet[group & 63];
        } else if (variant == NETHERNET_BASE64_STANDARD) {
            out[written++] = '=';
        }
    }

    return written;
}

static int base64_value(const char character, const nethernet_base64_variant variant)
{
    if (character >= 'A' && character <= 'Z') {
        return character - 'A';
    }

    if (character >= 'a' && character <= 'z') {
        return character - 'a' + 26;
    }

    if (character >= '0' && character <= '9') {
        return character - '0' + 52;
    }

    const bool standard = variant == NETHERNET_BASE64_STANDARD;
    const char sixty_two = standard ? '+' : '-';
    const char sixty_three = standard ? '/' : '_';

    if (character == sixty_two) {
        return 62;
    }

    return character == sixty_three ? 63 : -1;
}

bool nethernet_base64_decode(const char *text, const size_t size, const nethernet_base64_variant variant, uint8_t *out,
                             const size_t capacity, size_t *out_size)
{
    size_t padding = 0;

    while (padding < 2 && padding < size && text[size - 1 - padding] == '=') {
        ++padding;
    }

    if ((variant == NETHERNET_BASE64_STANDARD || padding > 0) && size % 4 != 0) {
        return false;
    }

    const size_t length = size - padding;

    if (length % 4 == 1) {
        return false;
    }

    const size_t decoded = (length / 4 * 3) + (length % 4 == 0 ? 0 : (length % 4) - 1);

    if (decoded > capacity) {
        return false;
    }

    uint32_t group = 0;
    unsigned bits = 0;
    size_t written = 0;

    for (size_t index = 0; index < length; ++index) {
        const int value = base64_value(text[index], variant);

        if (value < 0) {
            return false;
        }

        group = group << 6 | (uint32_t)value;
        bits += 6;

        if (bits >= 8) {
            bits -= 8;
            out[written++] = (uint8_t)(group >> bits);
        }
    }

    if ((group & ((1u << bits) - 1u)) != 0) {
        return false;
    }

    *out_size = written;

    return true;
}
