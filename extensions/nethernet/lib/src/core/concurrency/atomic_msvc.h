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
 * @file atomic_msvc.h
 * @brief Atomic operations for MSVC, built on the Interlocked intrinsics.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_CONCURRENCY_ATOMIC_MSVC_H
#define NETHERNET_CORE_CONCURRENCY_ATOMIC_MSVC_H

#include <intrin.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * Loads and stores: on x64, volatile accesses are not reordered with other memory accesses by the
 * hardware for the acquire/release cases, so a compiler barrier is enough. On ARM64 the
 * Interlocked operations provide the ordering.
 */
#ifdef _M_ARM64
#  define NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS 0
#else
#  define NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS 1
#endif

/** @brief Atomic 32-bit unsigned integer. */
typedef struct nethernet_atomic_u32 {
    volatile long value; /**< Accessed only through the functions below. */
} nethernet_atomic_u32;

/** @brief Atomic 64-bit unsigned integer. */
typedef struct nethernet_atomic_u64 {
    volatile __int64 value; /**< Accessed only through the functions below. */
} nethernet_atomic_u64;

/** @brief Atomic pointer. */
typedef struct nethernet_atomic_pointer {
    void *volatile value; /**< Accessed only through the functions below. */
} nethernet_atomic_pointer;

static inline uint32_t nethernet_atomic_u32_load(const nethernet_atomic_u32 *atomic)
{
#if NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS
    const uint32_t value = (uint32_t)atomic->value;
    _ReadWriteBarrier();

    return value;
#else
    return (uint32_t)_InterlockedOr((volatile long *)&atomic->value, 0);
#endif
}

static inline void nethernet_atomic_u32_store(nethernet_atomic_u32 *atomic, const uint32_t value)
{
#if NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS
    _ReadWriteBarrier();
    atomic->value = (long)value;
#else
    _InterlockedExchange(&atomic->value, (long)value);
#endif
}

static inline uint32_t nethernet_atomic_u32_exchange(nethernet_atomic_u32 *atomic, const uint32_t value)
{
    return (uint32_t)_InterlockedExchange(&atomic->value, (long)value);
}

static inline bool nethernet_atomic_u32_compare_exchange(nethernet_atomic_u32 *atomic, uint32_t *expected,
                                                         const uint32_t desired)
{
    const long previous = _InterlockedCompareExchange(&atomic->value, (long)desired, (long)*expected);

    if ((uint32_t)previous == *expected) {
        return true;
    }

    *expected = (uint32_t)previous;

    return false;
}

static inline uint32_t nethernet_atomic_u32_fetch_add(nethernet_atomic_u32 *atomic, const uint32_t value)
{
    return (uint32_t)_InterlockedExchangeAdd(&atomic->value, (long)value);
}

static inline uint32_t nethernet_atomic_u32_fetch_sub(nethernet_atomic_u32 *atomic, const uint32_t value)
{
    return (uint32_t)_InterlockedExchangeAdd(&atomic->value, -(long)value);
}

static inline uint64_t nethernet_atomic_u64_load(const nethernet_atomic_u64 *atomic)
{
#if NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS && defined(_M_X64)
    const uint64_t value = (uint64_t)atomic->value;
    _ReadWriteBarrier();

    return value;
#else
    return (uint64_t)_InterlockedOr64((volatile __int64 *)&atomic->value, 0);
#endif
}

static inline void nethernet_atomic_u64_store(nethernet_atomic_u64 *atomic, const uint64_t value)
{
#if NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS && defined(_M_X64)
    _ReadWriteBarrier();
    atomic->value = (__int64)value;
#else
    _InterlockedExchange64(&atomic->value, (__int64)value);
#endif
}

static inline uint64_t nethernet_atomic_u64_exchange(nethernet_atomic_u64 *atomic, const uint64_t value)
{
    return (uint64_t)_InterlockedExchange64(&atomic->value, (__int64)value);
}

static inline bool nethernet_atomic_u64_compare_exchange(nethernet_atomic_u64 *atomic, uint64_t *expected,
                                                         const uint64_t desired)
{
    const __int64 previous = _InterlockedCompareExchange64(&atomic->value, (__int64)desired, (__int64)*expected);

    if ((uint64_t)previous == *expected) {
        return true;
    }

    *expected = (uint64_t)previous;

    return false;
}

static inline uint64_t nethernet_atomic_u64_fetch_add(nethernet_atomic_u64 *atomic, const uint64_t value)
{
    return (uint64_t)_InterlockedExchangeAdd64(&atomic->value, (__int64)value);
}

static inline uint64_t nethernet_atomic_u64_fetch_sub(nethernet_atomic_u64 *atomic, const uint64_t value)
{
    return (uint64_t)_InterlockedExchangeAdd64(&atomic->value, -(__int64)value);
}

static inline void *nethernet_atomic_pointer_load(const nethernet_atomic_pointer *atomic)
{
#if NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS
    void *value = atomic->value;
    _ReadWriteBarrier();

    return value;
#else
    return _InterlockedCompareExchangePointer((void *volatile *)&atomic->value, NULL, NULL);
#endif
}

static inline void nethernet_atomic_pointer_store(nethernet_atomic_pointer *atomic, void *value)
{
#if NETHERNET_ATOMIC_MSVC_ORDERED_ACCESS
    _ReadWriteBarrier();
    atomic->value = value;
#else
    _InterlockedExchangePointer(&atomic->value, value);
#endif
}

static inline void *nethernet_atomic_pointer_exchange(nethernet_atomic_pointer *atomic, void *value)
{
    return _InterlockedExchangePointer(&atomic->value, value);
}

static inline bool nethernet_atomic_pointer_compare_exchange(nethernet_atomic_pointer *atomic, void **expected,
                                                             void *desired)
{
    void *previous = _InterlockedCompareExchangePointer(&atomic->value, desired, *expected);

    if (previous == *expected) {
        return true;
    }

    *expected = previous;

    return false;
}

#endif /* NETHERNET_CORE_CONCURRENCY_ATOMIC_MSVC_H */
