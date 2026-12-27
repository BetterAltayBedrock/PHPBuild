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
 * @file thread.c
 * @brief Operating system threads: argument checks and record management.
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
