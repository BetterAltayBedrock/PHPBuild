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
 * @file allocator.h
 * @brief Memory provider interface through which libnethernet obtains all of its memory.
 */

#ifndef NETHERNET_ALLOCATOR_H
#define NETHERNET_ALLOCATOR_H

#include <stddef.h>

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

/**
 * @brief Memory provider supplied by the application.
 *
 * libnethernet asks for a block whenever it needs one, also while it sends and receives messages, so both functions
 * should be fast. They may be called from several threads at the same time.
 */
typedef struct nethernet_allocator {
    /**
     * @brief Returns @p size bytes aligned to @p alignment, or null.
     *
     * @param context   The context field of this structure.
     * @param size      Number of bytes; never zero.
     * @param alignment Power of two.
     */
    void *(*allocate)(void *context, size_t size, size_t alignment);

    /**
     * @brief Returns a block obtained from allocate.
     *
     * @param context The context field of this structure.
     * @param block   Block to release; never null.
     * @param size    The size passed to allocate for this block.
     */
    void (*release)(void *context, void *block, size_t size);

    /** @brief Opaque value passed to both functions. */
    void *context;
} nethernet_allocator;

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_ALLOCATOR_H */
