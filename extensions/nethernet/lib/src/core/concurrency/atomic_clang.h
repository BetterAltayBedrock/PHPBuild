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
 * @file atomic_clang.h
 * @brief Atomic operations for clang and GCC, built on the __atomic builtins.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_CONCURRENCY_ATOMIC_CLANG_H
#define NETHERNET_CORE_CONCURRENCY_ATOMIC_CLANG_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Atomic 32-bit unsigned integer. */
typedef struct nethernet_atomic_u32 {
    uint32_t value; /**< Accessed only through the functions below. */
} nethernet_atomic_u32;

/** @brief Atomic 64-bit unsigned integer. */
typedef struct nethernet_atomic_u64 {
    uint64_t value; /**< Accessed only through the functions below. */
} nethernet_atomic_u64;

/** @brief Atomic pointer. */
typedef struct nethernet_atomic_pointer {
    void *value; /**< Accessed only through the functions below. */
} nethernet_atomic_pointer;

static inline uint32_t nethernet_atomic_u32_load(const nethernet_atomic_u32 *atomic)
{
    return __atomic_load_n(&atomic->value, __ATOMIC_ACQUIRE);
}

static inline void nethernet_atomic_u32_store(nethernet_atomic_u32 *atomic, uint32_t value)
{
    __atomic_store_n(&atomic->value, value, __ATOMIC_RELEASE);
}

static inline uint32_t nethernet_atomic_u32_exchange(nethernet_atomic_u32 *atomic, uint32_t value)
{
    return __atomic_exchange_n(&atomic->value, value, __ATOMIC_SEQ_CST);
}

static inline bool nethernet_atomic_u32_compare_exchange(nethernet_atomic_u32 *atomic, uint32_t *expected,
                                                         uint32_t desired)
{
    return __atomic_compare_exchange_n(&atomic->value, expected, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static inline uint32_t nethernet_atomic_u32_fetch_add(nethernet_atomic_u32 *atomic, uint32_t value)
{
    return __atomic_fetch_add(&atomic->value, value, __ATOMIC_SEQ_CST);
}

static inline uint32_t nethernet_atomic_u32_fetch_sub(nethernet_atomic_u32 *atomic, uint32_t value)
{
    return __atomic_fetch_sub(&atomic->value, value, __ATOMIC_SEQ_CST);
}

static inline uint64_t nethernet_atomic_u64_load(const nethernet_atomic_u64 *atomic)
{
    return __atomic_load_n(&atomic->value, __ATOMIC_ACQUIRE);
}

static inline void nethernet_atomic_u64_store(nethernet_atomic_u64 *atomic, uint64_t value)
{
    __atomic_store_n(&atomic->value, value, __ATOMIC_RELEASE);
}

static inline uint64_t nethernet_atomic_u64_exchange(nethernet_atomic_u64 *atomic, uint64_t value)
{
    return __atomic_exchange_n(&atomic->value, value, __ATOMIC_SEQ_CST);
}

static inline bool nethernet_atomic_u64_compare_exchange(nethernet_atomic_u64 *atomic, uint64_t *expected,
                                                         uint64_t desired)
{
    return __atomic_compare_exchange_n(&atomic->value, expected, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static inline uint64_t nethernet_atomic_u64_fetch_add(nethernet_atomic_u64 *atomic, uint64_t value)
{
    return __atomic_fetch_add(&atomic->value, value, __ATOMIC_SEQ_CST);
}

static inline uint64_t nethernet_atomic_u64_fetch_sub(nethernet_atomic_u64 *atomic, uint64_t value)
{
    return __atomic_fetch_sub(&atomic->value, value, __ATOMIC_SEQ_CST);
}

static inline void *nethernet_atomic_pointer_load(const nethernet_atomic_pointer *atomic)
{
    return __atomic_load_n(&atomic->value, __ATOMIC_ACQUIRE);
}

static inline void nethernet_atomic_pointer_store(nethernet_atomic_pointer *atomic, void *value)
{
    __atomic_store_n(&atomic->value, value, __ATOMIC_RELEASE);
}

static inline void *nethernet_atomic_pointer_exchange(nethernet_atomic_pointer *atomic, void *value)
{
    return __atomic_exchange_n(&atomic->value, value, __ATOMIC_SEQ_CST);
}

static inline bool nethernet_atomic_pointer_compare_exchange(nethernet_atomic_pointer *atomic, void **expected,
                                                             void *desired)
{
    return __atomic_compare_exchange_n(&atomic->value, expected, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

#endif /* NETHERNET_CORE_CONCURRENCY_ATOMIC_CLANG_H */
