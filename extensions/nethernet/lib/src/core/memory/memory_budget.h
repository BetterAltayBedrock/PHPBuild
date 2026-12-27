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
 * @file memory_budget.h
 * @brief Thread-safe accounting of the memory a runtime holds, with an optional upper bound.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_MEMORY_MEMORY_BUDGET_H
#define NETHERNET_CORE_MEMORY_MEMORY_BUDGET_H

#include <stdbool.h>
#include <stdint.h>

#include "core/concurrency/atomic.h"

/** @brief Memory counters shared by every worker of a runtime. */
typedef struct nethernet_memory_budget {
    uint64_t limit;                /**< Upper bound in bytes; zero for none. */
    nethernet_atomic_u64 in_use;   /**< Bytes reserved and not yet released. */
    nethernet_atomic_u64 peak;     /**< Highest value of @ref in_use. */
    nethernet_atomic_u64 refusals; /**< Reservations refused by the limit. */
} nethernet_memory_budget;

/**
 * @brief Initializes a budget.
 *
 * @param budget Budget to initialize.
 * @param limit  Upper bound in bytes; zero for none.
 */
void nethernet_memory_budget_init(nethernet_memory_budget *budget, uint64_t limit);

/**
 * @brief Reserves bytes against the budget.
 *
 * @param budget Budget.
 * @param bytes  Bytes to reserve.
 * @return False when the reservation would exceed the limit or overflow; nothing is reserved then.
 * @note Thread-safe.
 */
bool nethernet_memory_budget_reserve(nethernet_memory_budget *budget, uint64_t bytes);

/**
 * @brief Returns bytes reserved earlier.
 *
 * @param budget Budget.
 * @param bytes  Bytes to return.
 * @note Thread-safe.
 */
void nethernet_memory_budget_release(nethernet_memory_budget *budget, uint64_t bytes);

/** @brief Returns the bytes currently reserved. */
uint64_t nethernet_memory_budget_in_use(const nethernet_memory_budget *budget);

/** @brief Returns the highest number of bytes reserved at once. */
uint64_t nethernet_memory_budget_peak(const nethernet_memory_budget *budget);

/** @brief Returns the number of refused reservations. */
uint64_t nethernet_memory_budget_refusals(const nethernet_memory_budget *budget);

#endif /* NETHERNET_CORE_MEMORY_MEMORY_BUDGET_H */
