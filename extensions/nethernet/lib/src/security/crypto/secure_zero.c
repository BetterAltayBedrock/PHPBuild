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
 * @file secure_zero.c
 * @brief Erasure of secrets that the compiler cannot remove as a dead store.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/secure_zero.h"

#include <mbedtls/platform_util.h>

void nethernet_secure_zero(void *data, const size_t size)
{
    if (data != NULL && size > 0) {
        mbedtls_platform_zeroize(data, size);
    }
}
