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
 * @file random_uuid.c
 * @brief Random version 4 UUIDs in text form.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/random_uuid.h"

#include <stdint.h>

#include "security/crypto/random.h"

nethernet_status nethernet_random_uuid(char out[NETHERNET_UUID_TEXT_SIZE], const bool uppercase)
{
    static const char lower[] = "0123456789abcdef";
    static const char upper[] = "0123456789ABCDEF";
    const char *digits = uppercase ? upper : lower;
    uint8_t bytes[16];
    const nethernet_status status = nethernet_random_fill(bytes, sizeof(bytes));

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    bytes[6] = (uint8_t)((bytes[6] & 0x0fu) | 0x40u);
    bytes[8] = (uint8_t)((bytes[8] & 0x3fu) | 0x80u);
    size_t offset = 0;

    for (size_t index = 0; index < sizeof(bytes); ++index) {
        if (index == 4 || index == 6 || index == 8 || index == 10) {
            out[offset++] = '-';
        }

        out[offset++] = digits[bytes[index] >> 4];
        out[offset++] = digits[bytes[index] & 15];
    }

    out[offset] = '\0';

    return NETHERNET_STATUS_OK;
}
