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
 * @file random.h
 * @brief Cryptographically secure random bytes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_RANDOM_H
#define NETHERNET_SECURITY_CRYPTO_RANDOM_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

/**
 * @brief Fills a buffer with random bytes.
 *
 * @param buffer Destination; may be null when @p size is zero.
 * @param size   Number of bytes.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 * @note Thread-safe. Requires nethernet_crypto_library_acquire().
 */
nethernet_status nethernet_random_fill(void *buffer, size_t size);

/**
 * @brief Draws a random 64-bit value.
 *
 * @param out_value Receives the value.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_random_u64(uint64_t *out_value);

#endif /* NETHERNET_SECURITY_CRYPTO_RANDOM_H */
