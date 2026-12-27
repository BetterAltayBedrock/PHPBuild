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
 * @file secure_zero.h
 * @brief Erasure of secrets that the compiler cannot remove as a dead store.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_SECURE_ZERO_H
#define NETHERNET_SECURITY_CRYPTO_SECURE_ZERO_H

#include <stddef.h>

/**
 * @brief Overwrites a byte range with zeros.
 *
 * @param data Bytes; may be null when @p size is zero.
 * @param size Number of bytes.
 */
void nethernet_secure_zero(void *data, size_t size);

#endif /* NETHERNET_SECURITY_CRYPTO_SECURE_ZERO_H */
