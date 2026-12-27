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
 * @file checked_size.h
 * @brief Size arithmetic that reports overflow instead of wrapping.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_BASE_CHECKED_SIZE_H
#define NETHERNET_CORE_BASE_CHECKED_SIZE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Adds two sizes.
 *
 * @param left       First operand.
 * @param right      Second operand.
 * @param out_sum    Receives the sum when it fits.
 * @return False when the sum exceeds SIZE_MAX; @p out_sum is then unchanged.
 */
static inline bool nethernet_size_add(const size_t left, const size_t right, size_t *out_sum)
{
    if (left > SIZE_MAX - right) {
        return false;
    }

    *out_sum = left + right;

    return true;
}

/**
 * @brief Multiplies two sizes.
 *
 * @param left        First operand.
 * @param right       Second operand.
 * @param out_product Receives the product when it fits.
 * @return False when the product exceeds SIZE_MAX; @p out_product is then unchanged.
 */
static inline bool nethernet_size_multiply(const size_t left, const size_t right, size_t *out_product)
{
    if (left != 0 && right > SIZE_MAX / left) {
        return false;
    }

    *out_product = left * right;

    return true;
}

/**
 * @brief Rounds a size up to a multiple of a power of two.
 *
 * @param value       Size to round.
 * @param alignment   Power of two.
 * @param out_aligned Receives the rounded size when it fits.
 * @return False when the result exceeds SIZE_MAX; @p out_aligned is then unchanged.
 */
static inline bool nethernet_size_align_up(const size_t value, const size_t alignment, size_t *out_aligned)
{
    size_t padded = 0;

    if (!nethernet_size_add(value, alignment - 1, &padded)) {
        return false;
    }

    *out_aligned = padded & ~(alignment - 1);

    return true;
}

/**
 * @brief Converts a 64-bit size the caller already bounded by SIZE_MAX to size_t.
 *
 * Narrows only on targets whose size_t is smaller than 64 bits; elsewhere the value passes unchanged.
 */
static inline size_t nethernet_size_from_u64(const uint64_t value)
{
#if SIZE_MAX < UINT64_MAX
    return (size_t)value;
#else
    return value;
#endif
}

#endif /* NETHERNET_CORE_BASE_CHECKED_SIZE_H */
