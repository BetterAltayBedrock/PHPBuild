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
 * @file metered_allocator.h
 * @brief Provider adapter that charges every allocation to a memory budget before forwarding it.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_MEMORY_METERED_ALLOCATOR_H
#define NETHERNET_CORE_MEMORY_METERED_ALLOCATOR_H

#include "nethernet/allocator.h"
#include "core/memory/memory_budget.h"

/** @brief Adapter state; must outlive every block it hands out. */
typedef struct nethernet_metered_allocator {
    nethernet_allocator backing;     /**< Provider that supplies the memory. */
    nethernet_memory_budget *budget; /**< Budget charged for every block. */
    nethernet_allocator interface;   /**< Provider interface that routes through this adapter. */
} nethernet_metered_allocator;

/**
 * @brief Initializes the adapter.
 *
 * @param metered Adapter to initialize.
 * @param backing Provider that supplies the memory; copied.
 * @param budget  Budget charged for every block; must outlive the adapter.
 */
void nethernet_metered_allocator_init(nethernet_metered_allocator *metered, const nethernet_allocator *backing,
                                      nethernet_memory_budget *budget);

/**
 * @brief Returns the provider interface of the adapter.
 *
 * @param metered Initialized adapter.
 * @return Provider whose allocations are charged to the budget. Thread-safe when the backing
 *         provider is.
 */
const nethernet_allocator *nethernet_metered_allocator_interface(const nethernet_metered_allocator *metered);

#endif /* NETHERNET_CORE_MEMORY_METERED_ALLOCATOR_H */
