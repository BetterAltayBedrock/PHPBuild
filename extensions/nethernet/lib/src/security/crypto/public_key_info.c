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
 * @file public_key_info.c
 * @brief DER SubjectPublicKeyInfo of P-256 and P-384 keys.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/public_key_info.h"

#include <string.h>

/* SEQUENCE { SEQUENCE { id-ecPublicKey, curve }, BIT STRING { 0x00, 0x04 || x || y } } up to the point marker. */
static const uint8_t p256_prefix[] = {
    0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01, 0x06,
    0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00, 0x04,
};
static const uint8_t p384_prefix[] = {
    0x30, 0x76, 0x30, 0x10, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02,
    0x01, 0x06, 0x05, 0x2b, 0x81, 0x04, 0x00, 0x22, 0x03, 0x62, 0x00, 0x04,
};

typedef struct public_key_layout {
    const uint8_t *prefix;
    size_t prefix_size;
    size_t coordinate_size;
    nethernet_signature_algorithm algorithm;
} public_key_layout;

static const public_key_layout layouts[] = {
    {
        .prefix = p256_prefix,
        .prefix_size = sizeof(p256_prefix),
        .coordinate_size = NETHERNET_EC_P256_COORDINATE_SIZE,
        .algorithm = NETHERNET_SIGNATURE_ES256,
    },
    {
        .prefix = p384_prefix,
        .prefix_size = sizeof(p384_prefix),
        .coordinate_size = NETHERNET_EC_P384_COORDINATE_SIZE,
        .algorithm = NETHERNET_SIGNATURE_ES384,
    },
};

nethernet_status nethernet_public_key_info_read(const uint8_t *der, const size_t size, nethernet_ec_public_point *out)
{
    for (size_t index = 0; index < sizeof(layouts) / sizeof(layouts[0]); ++index) {
        const public_key_layout *layout = &layouts[index];

        if (size != layout->prefix_size + (2 * layout->coordinate_size) ||
            memcmp(der, layout->prefix, layout->prefix_size) != 0) {
            continue;
        }

        out->algorithm = layout->algorithm;
        out->size = layout->coordinate_size;
        memcpy(out->x, der + layout->prefix_size, layout->coordinate_size);
        memcpy(out->y, der + layout->prefix_size + layout->coordinate_size, layout->coordinate_size);

        return NETHERNET_STATUS_OK;
    }

    return NETHERNET_STATUS_MALFORMED;
}

size_t nethernet_public_key_info_write(const nethernet_ec_public_point *point, uint8_t *out, const size_t capacity)
{
    const public_key_layout *layout = point->algorithm == NETHERNET_SIGNATURE_ES256 ? &layouts[0] : &layouts[1];
    const size_t size = layout->prefix_size + (2 * layout->coordinate_size);

    if (capacity < size || point->size != layout->coordinate_size) {
        return 0;
    }

    memcpy(out, layout->prefix, layout->prefix_size);
    memcpy(out + layout->prefix_size, point->x, layout->coordinate_size);
    memcpy(out + layout->prefix_size + layout->coordinate_size, point->y, layout->coordinate_size);

    return size;
}
