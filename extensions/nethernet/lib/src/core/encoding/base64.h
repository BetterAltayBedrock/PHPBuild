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
 * @file base64.h
 * @brief Base64 in the standard and URL-safe alphabets (RFC 4648), with or without padding.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_ENCODING_BASE64_H
#define NETHERNET_CORE_ENCODING_BASE64_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Alphabet and padding. */
typedef enum nethernet_base64_variant {
    NETHERNET_BASE64_STANDARD = 0, /**< "+/" with "=" padding. */
    NETHERNET_BASE64_URL,          /**< "-_" without padding, as JOSE uses. */
} nethernet_base64_variant;

/** @brief Returns the encoded length of @p size bytes, without terminator. */
size_t nethernet_base64_encoded_size(size_t size, nethernet_base64_variant variant);

/**
 * @brief Encodes bytes.
 *
 * @param data     Bytes.
 * @param size     Number of bytes.
 * @param variant  Alphabet.
 * @param out      Destination of nethernet_base64_encoded_size() characters; no terminator is written.
 * @param capacity Destination size.
 * @return Characters written, or zero when the destination is too small and @p size is not zero.
 */
size_t nethernet_base64_encode(const void *data, size_t size, nethernet_base64_variant variant, char *out,
                               size_t capacity);

/**
 * @brief Decodes text; the standard variant requires correct padding, the URL variant accepts none or correct.
 *
 * @param text     Characters.
 * @param size     Number of characters.
 * @param variant  Alphabet.
 * @param out      Destination.
 * @param capacity Destination size.
 * @param out_size Receives the bytes written.
 * @return False for characters outside the alphabet, bad padding, non-zero trailing bits or a small destination.
 */
bool nethernet_base64_decode(const char *text, size_t size, nethernet_base64_variant variant, uint8_t *out,
                             size_t capacity, size_t *out_size);

#endif /* NETHERNET_CORE_ENCODING_BASE64_H */
