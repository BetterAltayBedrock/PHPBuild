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
 * @file atomic.h
 * @brief Atomic integers and pointers, implemented with the builtins of each supported compiler.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
