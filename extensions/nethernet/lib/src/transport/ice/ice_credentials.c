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
 * @file ice_credentials.c
 * @brief ICE username fragment and password.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/ice/ice_credentials.h"

#include <stdbool.h>

#include "core/encoding/bounded_text.h"
#include "security/crypto/random.h"

#define ICE_CREDENTIALS_UFRAG_SIZE    8u
#define ICE_CREDENTIALS_PASSWORD_SIZE 24u

static const char ice_text_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static bool ice_credentials_is_ice_char(const char character)
{
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           (character >= '0' && character <= '9') || character == '+' || character == '/';
}

static bool ice_credentials_valid(const char *text, const size_t minimum, const size_t limit)
{
    const size_t length = nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT);

    if (length < minimum || length > limit) {
        return false;
    }

    for (size_t index = 0; index < length; index++) {
        if (!ice_credentials_is_ice_char(text[index])) {
            return false;
        }
    }

    return true;
}

static nethernet_status ice_credentials_fill(char *text, const size_t size)
{
    uint8_t random[ICE_CREDENTIALS_PASSWORD_SIZE];
    const nethernet_status status = nethernet_random_fill(random, size);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    /* 64 symbols: six random bits per character keep the distribution uniform. */
    for (size_t index = 0; index < size; index++) {
        text[index] = ice_text_alphabet[random[index] & 0x3fu];
    }

    text[size] = '\0';

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_ice_credentials_generate(nethernet_ice_credentials *out_credentials)
{
    const nethernet_status status = ice_credentials_fill(out_credentials->ufrag, ICE_CREDENTIALS_UFRAG_SIZE);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    return ice_credentials_fill(out_credentials->password, ICE_CREDENTIALS_PASSWORD_SIZE);
}

nethernet_status nethernet_ice_credentials_set(const char *ufrag, const char *password,
                                               nethernet_ice_credentials *out_credentials)
{
    if (ufrag == NULL || password == NULL || !ice_credentials_valid(ufrag, 4, NETHERNET_ICE_UFRAG_LIMIT) ||
        !ice_credentials_valid(password, 22, NETHERNET_ICE_PASSWORD_LIMIT)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_ARRAY_TEXT_COPY(out_credentials->ufrag, ufrag) &&
                   NETHERNET_ARRAY_TEXT_COPY(out_credentials->password, password)
               ? NETHERNET_STATUS_OK
               : NETHERNET_STATUS_MALFORMED;
}
