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
 * @file counting_allocator.c
 * @brief Test memory provider that counts live blocks and can be told to fail.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
