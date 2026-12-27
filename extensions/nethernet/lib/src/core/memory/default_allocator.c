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
 * @file default_allocator.c
 * @brief Memory provider backed by the C library.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/memory/default_allocator.h"

#include <stdint.h>
#include <stdlib.h>

#include "core/base/checked_size.h"

/*
 * Aligned blocks are carved from a larger malloc block; the pointer malloc returned is stored just
 * before the aligned address so release can find it.
 */
static void *default_allocator_allocate(void *context, const size_t size, size_t alignment)
{
    (void)context;

    if (alignment < sizeof(void *)) {
        alignment = sizeof(void *);
    }

    if ((alignment & (alignment - 1)) != 0) {
        return NULL;
    }

    size_t total = 0;

    if (!nethernet_size_add(size, alignment, &total) || !nethernet_size_add(total, sizeof(void *), &total)) {
        return NULL;
    }

    void *raw = malloc(total);

    if (raw == NULL) {
        return NULL;
    }

    const uintptr_t first_usable = (uintptr_t)raw + sizeof(void *);
    const uintptr_t aligned = (first_usable + alignment - 1) & ~(alignment - 1);
    ((void **)aligned)[-1] = raw;

    return (void *)aligned;
}

static void default_allocator_release(void *context, void *block, const size_t size)
{
    (void)context;
    (void)size;

    free(((void **)block)[-1]);
}

const nethernet_allocator *nethernet_default_allocator(void)
{
    static const nethernet_allocator allocator = {
        .allocate = default_allocator_allocate,
        .release = default_allocator_release,
        .context = NULL,
    };

    return &allocator;
}
