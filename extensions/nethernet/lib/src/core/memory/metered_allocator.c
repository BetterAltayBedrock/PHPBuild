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
 * @file metered_allocator.c
 * @brief Provider adapter that charges allocations to a memory budget.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/memory/metered_allocator.h"

#include "core/memory/allocation.h"

static void *metered_allocator_allocate(void *context, const size_t size, const size_t alignment)
{
    const nethernet_metered_allocator *metered = context;

    if (!nethernet_memory_budget_reserve(metered->budget, size)) {
        return NULL;
    }

    void *block = metered->backing.allocate(metered->backing.context, size, alignment);

    if (block == NULL) {
        nethernet_memory_budget_release(metered->budget, size);
    }

    return block;
}

static void metered_allocator_release(void *context, void *block, const size_t size)
{
    const nethernet_metered_allocator *metered = context;

    metered->backing.release(metered->backing.context, block, size);
    nethernet_memory_budget_release(metered->budget, size);
}

void nethernet_metered_allocator_init(nethernet_metered_allocator *metered, const nethernet_allocator *backing,
                                      nethernet_memory_budget *budget)
{
    metered->backing = *backing;
    metered->budget = budget;
    metered->interface = (nethernet_allocator){
        .allocate = metered_allocator_allocate,
        .release = metered_allocator_release,
        .context = metered,
    };
}

const nethernet_allocator *nethernet_metered_allocator_interface(const nethernet_metered_allocator *metered)
{
    return &metered->interface;
}
