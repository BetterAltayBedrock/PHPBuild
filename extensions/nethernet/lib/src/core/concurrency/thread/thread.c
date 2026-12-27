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
 * @file thread.c
 * @brief Operating system threads: argument checks and record management.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/concurrency/thread/thread.h"

#include <stdalign.h>
#include <string.h>

#include "core/concurrency/thread/thread_os.h"
#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"

nethernet_status nethernet_thread_start(const nethernet_allocator *allocator, const char *name,
                                        const nethernet_thread_entry entry, void *argument,
                                        nethernet_thread **out_thread)
{
    if (!nethernet_allocator_is_valid(allocator) || entry == NULL || out_thread == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_thread = NULL;
    nethernet_thread *thread = nethernet_allocate_zeroed(allocator, sizeof(*thread), alignof(nethernet_thread));

    if (thread == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    thread->allocator = *allocator;
    thread->entry = entry;
    thread->argument = argument;

    if (name != NULL) {
        size_t length = nethernet_bounded_length(name, NETHERNET_TEXT_LIMIT);
        length = length > NETHERNET_THREAD_NAME_LIMIT ? NETHERNET_THREAD_NAME_LIMIT : length;
        memcpy(thread->name, name, length);
        thread->name[length] = '\0';
    }

    const nethernet_status status = nethernet_thread_os_start(thread);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, thread, sizeof(*thread));

        return status;
    }

    *out_thread = thread;

    return NETHERNET_STATUS_OK;
}

void nethernet_thread_join(nethernet_thread *thread)
{
    if (thread == NULL) {
        return;
    }

    nethernet_thread_os_join(thread);
    const nethernet_allocator allocator = thread->allocator;
    nethernet_release(&allocator, thread, sizeof(*thread));
}

uint64_t nethernet_thread_current_id(void)
{
    return nethernet_thread_os_current_id();
}

void nethernet_thread_sleep_ms(const uint32_t milliseconds)
{
    nethernet_thread_os_sleep_ms(milliseconds);
}
