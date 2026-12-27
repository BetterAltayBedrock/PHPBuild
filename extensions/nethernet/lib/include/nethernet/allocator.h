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
 * @file allocator.h
 * @brief Memory provider interface through which libnethernet obtains all of its memory.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
