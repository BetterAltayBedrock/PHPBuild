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
 * @file counting_allocator.c
 * @brief Test memory provider that counts live blocks and can be told to fail.
 */

#include "counting_allocator.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Each block is preceded by a header that records its size, so releases can be checked. */
typedef struct counting_block_header {
    void *raw;
    size_t size;
} counting_block_header;

static void *counting_allocate(void *context, const size_t size, const size_t alignment)
{
    counting_allocator *counter = context;

    if (counter->total_allocations >= counter->allowed) {
        return NULL;
    }

    const size_t overhead = sizeof(counting_block_header) + alignment;
    void *raw = malloc(size + overhead);

    if (raw == NULL) {
        return NULL;
    }

    const uintptr_t first = (uintptr_t)raw + sizeof(counting_block_header);
    const uintptr_t aligned = (first + alignment - 1) & ~(alignment - 1);
    const counting_block_header header = {.raw = raw, .size = size};
    memcpy((void *)(aligned - sizeof(header)), &header, sizeof(header));
    memset((void *)aligned, 0xa5, size);

    counter->live_blocks++;
    counter->live_bytes += size;
    counter->total_allocations++;

    return (void *)aligned;
}

static void counting_release(void *context, void *block, const size_t size)
{
    counting_allocator *counter = context;
    counting_block_header header;
    memcpy(&header, (uint8_t *)block - sizeof(header), sizeof(header));

    if (header.size != size) {
        counter->size_mismatch = true;
    }

    memset(block, 0x5a, header.size);
    counter->live_blocks--;
    counter->live_bytes -= header.size;
    free(header.raw);
}

void counting_allocator_reset(counting_allocator *counter)
{
    *counter = (counting_allocator){.allowed = SIZE_MAX};
}

nethernet_allocator counting_allocator_interface(counting_allocator *counter)
{
    return (nethernet_allocator){.allocate = counting_allocate, .release = counting_release, .context = counter};
}
