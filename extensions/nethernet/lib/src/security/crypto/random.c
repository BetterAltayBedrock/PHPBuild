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
 * @file random.c
 * @brief Cryptographically secure random bytes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/random.h"

#include <string.h>

#include <psa/crypto.h>

nethernet_status nethernet_random_fill(void *buffer, const size_t size)
{
    if (size == 0) {
        return NETHERNET_STATUS_OK;
    }

    return psa_generate_random(buffer, size) == PSA_SUCCESS ? NETHERNET_STATUS_OK : NETHERNET_STATUS_CRYPTO_FAILURE;
}

nethernet_status nethernet_random_u64(uint64_t *out_value)
{
    uint8_t bytes[sizeof(uint64_t)];
    const nethernet_status status = nethernet_random_fill(bytes, sizeof(bytes));

    if (status == NETHERNET_STATUS_OK) {
        memcpy(out_value, bytes, sizeof(bytes));
    }

    return status;
}
