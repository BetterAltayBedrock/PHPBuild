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
 * @file thread.h
 * @brief Operating system threads.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_CONCURRENCY_THREAD_THREAD_H
#define NETHERNET_CORE_CONCURRENCY_THREAD_THREAD_H

#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Running thread; released by nethernet_thread_join(). */
typedef struct nethernet_thread nethernet_thread;

/**
 * @brief Function run by a thread.
 *
 * @param argument Value passed to nethernet_thread_start().
 */
typedef void (*nethernet_thread_entry)(void *argument);

/** @brief Longest thread name kept, in bytes, without the terminator. */
#define NETHERNET_THREAD_NAME_LIMIT 15u

/**
 * @brief Starts a thread.
 *
 * @param allocator  Provider of the thread record; must outlive the thread.
 * @param name       Name shown by debuggers; truncated to NETHERNET_THREAD_NAME_LIMIT bytes. May be null.
 * @param entry      Function to run.
 * @param argument   Value passed to @p entry.
 * @param out_thread Receives the thread, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_thread_start(const nethernet_allocator *allocator, const char *name,
                                        nethernet_thread_entry entry, void *argument, nethernet_thread **out_thread);

/**
 * @brief Waits for a thread to return from its entry and releases it.
 *
 * @param thread Thread to join; must not be the calling thread.
 */
void nethernet_thread_join(nethernet_thread *thread);

/**
 * @brief Returns an identifier of the calling thread, unique among running threads.
 *
 * @return Non-zero identifier.
 */
uint64_t nethernet_thread_current_id(void);

/**
 * @brief Suspends the calling thread for at least a number of milliseconds.
 *
 * The system may wake the thread later than asked, by up to its timer granularity.
 *
 * @param milliseconds Shortest pause; zero gives up the rest of the time slice.
 */
void nethernet_thread_sleep_ms(uint32_t milliseconds);

#endif /* NETHERNET_CORE_CONCURRENCY_THREAD_THREAD_H */
