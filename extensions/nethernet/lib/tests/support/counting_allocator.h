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
 * @file counting_allocator.h
 * @brief Test memory provider that counts live blocks and can be told to fail.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TESTS_COUNTING_ALLOCATOR_H
#define NETHERNET_TESTS_COUNTING_ALLOCATOR_H

#include <stdbool.h>
#include <stddef.h>

#include "nethernet/allocator.h"

/** @brief State of a counting provider. */
typedef struct counting_allocator {
    size_t live_blocks;       /**< Blocks allocated and not yet released. */
    size_t live_bytes;        /**< Bytes allocated and not yet released. */
    size_t total_allocations; /**< Successful allocations so far. */
    size_t allowed;           /**< Allocations allowed before failing; SIZE_MAX for no limit. */
    bool size_mismatch;       /**< Set when a release reports a size different from its allocation. */
} counting_allocator;

/**
 * @brief Resets the counters and allows unlimited allocations.
 *
 * @param counter State to reset.
 */
void counting_allocator_reset(counting_allocator *counter);

/**
 * @brief Returns a provider interface backed by @p counter.
 *
 * @param counter State used as the provider context.
 * @return Provider whose context is @p counter.
 */
nethernet_allocator counting_allocator_interface(counting_allocator *counter);

#endif /* NETHERNET_TESTS_COUNTING_ALLOCATOR_H */
