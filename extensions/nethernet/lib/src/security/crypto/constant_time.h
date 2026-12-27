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
 * @file constant_time.h
 * @brief Comparisons whose duration does not depend on the compared bytes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_CONSTANT_TIME_H
#define NETHERNET_SECURITY_CRYPTO_CONSTANT_TIME_H

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Compares two byte ranges of equal length without early exit.
 *
 * @param left  First range.
 * @param right Second range.
 * @param size  Number of bytes compared.
 * @return True when the ranges are equal.
 */
bool nethernet_constant_time_equal(const void *left, const void *right, size_t size);

#endif /* NETHERNET_SECURITY_CRYPTO_CONSTANT_TIME_H */
