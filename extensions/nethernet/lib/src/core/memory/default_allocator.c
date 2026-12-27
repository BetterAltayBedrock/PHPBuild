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
 * @file default_allocator.c
 * @brief Memory provider backed by the C library.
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
