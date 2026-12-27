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
 * @file constant_time.c
 * @brief Comparisons whose duration does not depend on the compared bytes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/constant_time.h"

#include <stdint.h>

bool nethernet_constant_time_equal(const void *left, const void *right, const size_t size)
{
    const volatile uint8_t *left_bytes = left;
    const volatile uint8_t *right_bytes = right;
    uint8_t difference = 0;

    for (size_t index = 0; index < size; index++) {
        difference = (uint8_t)((unsigned)difference | ((unsigned)left_bytes[index] ^ (unsigned)right_bytes[index]));
    }

    return difference == 0;
}
