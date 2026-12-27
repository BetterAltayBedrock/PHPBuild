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
 * @file thread_os.h
 * @brief Thread record and the functions each platform variant of the thread object provides.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_CONCURRENCY_THREAD_THREAD_OS_H
#define NETHERNET_CORE_CONCURRENCY_THREAD_THREAD_OS_H

#include "core/concurrency/thread/thread.h"

/** @brief Thread record shared by thread.c and its platform variant. */
struct nethernet_thread {
    nethernet_allocator allocator;              /**< Provider of this record. */
    nethernet_thread_entry entry;               /**< Function to run. */
    void *argument;                             /**< Argument of @ref entry. */
    char name[NETHERNET_THREAD_NAME_LIMIT + 1]; /**< Null-terminated name. */
    uint64_t native_handle;                     /**< Platform handle of the thread. */
};

/**
 * @brief Creates the operating system thread for a prepared record.
 *
 * @param thread Record with entry, argument and name set.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_thread_os_start(nethernet_thread *thread);

/**
 * @brief Waits for the operating system thread and releases its handle.
 *
 * @param thread Started record.
 */
void nethernet_thread_os_join(nethernet_thread *thread);

/** @brief Returns the platform identifier of the calling thread. */
uint64_t nethernet_thread_os_current_id(void);

/**
 * @brief Suspends the calling thread.
 *
 * @param milliseconds Shortest pause.
 */
void nethernet_thread_os_sleep_ms(uint32_t milliseconds);

#endif /* NETHERNET_CORE_CONCURRENCY_THREAD_THREAD_OS_H */
