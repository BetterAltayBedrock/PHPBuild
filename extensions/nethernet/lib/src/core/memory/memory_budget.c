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
 * @file memory_budget.c
 * @brief Thread-safe accounting of the memory a runtime holds.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/memory/memory_budget.h"

#include <stdbool.h>

void nethernet_memory_budget_init(nethernet_memory_budget *budget, const uint64_t limit)
{
    budget->limit = limit;
    nethernet_atomic_u64_store(&budget->in_use, 0);
    nethernet_atomic_u64_store(&budget->peak, 0);
    nethernet_atomic_u64_store(&budget->refusals, 0);
}

static void memory_budget_raise_peak(nethernet_memory_budget *budget, const uint64_t candidate)
{
    uint64_t peak = nethernet_atomic_u64_load(&budget->peak);

    bool raised = false;

    while (candidate > peak && !raised) {
        raised = nethernet_atomic_u64_compare_exchange(&budget->peak, &peak, candidate);
    }
}

bool nethernet_memory_budget_reserve(nethernet_memory_budget *budget, const uint64_t bytes)
{
    uint64_t current = nethernet_atomic_u64_load(&budget->in_use);
    uint64_t desired;

    do {
        const bool overflows = current > UINT64_MAX - bytes;
        const bool over_limit = budget->limit != 0 && (overflows || current + bytes > budget->limit);

        if (overflows || over_limit) {
            nethernet_atomic_u64_fetch_add(&budget->refusals, 1);

            return false;
        }

        desired = current + bytes;
    } while (!nethernet_atomic_u64_compare_exchange(&budget->in_use, &current, desired));

    memory_budget_raise_peak(budget, desired);

    return true;
}

void nethernet_memory_budget_release(nethernet_memory_budget *budget, const uint64_t bytes)
{
    nethernet_atomic_u64_fetch_sub(&budget->in_use, bytes);
}

uint64_t nethernet_memory_budget_in_use(const nethernet_memory_budget *budget)
{
    return nethernet_atomic_u64_load(&budget->in_use);
}

uint64_t nethernet_memory_budget_peak(const nethernet_memory_budget *budget)
{
    return nethernet_atomic_u64_load(&budget->peak);
}

uint64_t nethernet_memory_budget_refusals(const nethernet_memory_budget *budget)
{
    return nethernet_atomic_u64_load(&budget->refusals);
}
