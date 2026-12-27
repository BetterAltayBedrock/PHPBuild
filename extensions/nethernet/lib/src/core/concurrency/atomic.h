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
 * @file atomic.h
 * @brief Atomic integers and pointers, implemented with the builtins of each supported compiler.
 */

#ifndef NETHERNET_CORE_CONCURRENCY_ATOMIC_H
#define NETHERNET_CORE_CONCURRENCY_ATOMIC_H

/*
 * Interface, identical for both implementations:
 *
 *   nethernet_atomic_u32, nethernet_atomic_u64, nethernet_atomic_pointer
 *
 *   T    nethernet_atomic_<type>_load(const nethernet_atomic_<type> *atomic)              acquire
 *   void nethernet_atomic_<type>_store(nethernet_atomic_<type> *atomic, T value)          release
 *   T    nethernet_atomic_<type>_exchange(nethernet_atomic_<type> *atomic, T value)       sequentially consistent
 *   bool nethernet_atomic_<type>_compare_exchange(nethernet_atomic_<type> *atomic, T *expected, T desired)
 *                                                                                  sequentially consistent;
 *                                                                                  on failure *expected
 *                                                                                  receives the current value
 *   T    nethernet_atomic_u32_fetch_add / _fetch_sub, nethernet_atomic_u64_fetch_add / _fetch_sub
 *                                                                                  sequentially consistent;
 *                                                                                  return the previous value
 *
 * Objects are initialized with nethernet_atomic_<type>_store() before they are shared.
 */
#if defined(_MSC_VER) && !defined(__clang__)
#  include "core/concurrency/atomic_msvc.h"
#else
#  include "core/concurrency/atomic_clang.h"
#endif

#endif /* NETHERNET_CORE_CONCURRENCY_ATOMIC_H */
