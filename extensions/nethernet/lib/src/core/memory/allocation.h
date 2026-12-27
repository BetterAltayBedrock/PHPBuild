/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file allocation.h
 * @brief Calls into a nethernet_allocator, with the checks every caller would otherwise repeat.
 */

#ifndef NETHERNET_CORE_MEMORY_ALLOCATION_H
#define NETHERNET_CORE_MEMORY_ALLOCATION_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "nethernet/allocator.h"

/** @brief Alignment used when a caller has no stricter requirement. */
#define NETHERNET_DEFAULT_ALIGNMENT ((size_t)16)

/**
 * @brief Reports whether a provider has both functions set.
 *
 * @param allocator Provider to check; may be null.
 * @return True when the provider can be used.
 */
static inline bool nethernet_allocator_is_valid(const nethernet_allocator *allocator)
{
    return allocator != NULL && allocator->allocate != NULL && allocator->release != NULL;
}

/**
 * @brief Requests a block from a provider.
 *
 * @param allocator Provider.
 * @param size      Number of bytes; zero returns null.
 * @param alignment Power of two.
 * @return Block, or null when the provider refuses.
 */
static inline void *nethernet_allocate(const nethernet_allocator *allocator, const size_t size, const size_t alignment)
{
    if (size == 0) {
        return NULL;
    }

    return allocator->allocate(allocator->context, size, alignment);
}

/**
 * @brief Requests a block and fills it with zeros.
 *
 * @param allocator Provider.
 * @param size      Number of bytes; zero returns null.
 * @param alignment Power of two.
 * @return Zeroed block, or null when the provider refuses.
 */
static inline void *nethernet_allocate_zeroed(const nethernet_allocator *allocator, const size_t size,
                                              const size_t alignment)
{
    void *block = nethernet_allocate(allocator, size, alignment);

    if (block != NULL) {
        memset(block, 0, size);
    }

    return block;
}

/**
 * @brief Returns a block to its provider.
 *
 * @param allocator Provider that supplied the block.
 * @param block     Block to release; null is ignored.
 * @param size      Size requested for the block.
 */
static inline void nethernet_release(const nethernet_allocator *allocator, void *block, const size_t size)
{
    if (block != NULL) {
        allocator->release(allocator->context, block, size);
    }
}

#endif /* NETHERNET_CORE_MEMORY_ALLOCATION_H */
