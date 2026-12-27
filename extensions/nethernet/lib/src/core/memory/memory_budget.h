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
 * @file memory_budget.h
 * @brief Thread-safe accounting of the memory a runtime holds, with an optional upper bound.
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
