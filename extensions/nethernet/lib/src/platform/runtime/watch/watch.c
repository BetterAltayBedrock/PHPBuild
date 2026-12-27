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
 * @file watch.c
 * @brief Watches of descriptors and sockets the application owns: validation and the calls shared by the platforms.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/watch.h"

#include <stdalign.h>

#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/watch/watch_os.h"

#define WATCH_INTEREST_MASK (NETHERNET_WATCH_READABLE | NETHERNET_WATCH_WRITABLE)

nethernet_status nethernet_watch_create(nethernet_runtime *runtime, const nethernet_os_handle handle,
                                        nethernet_watch_function function, void *user, nethernet_watch **out_watch)
{
    if (runtime == NULL || function == NULL || out_watch == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_watch = NULL;

    if (!nethernet_runtime_caller_driven(runtime)) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    const nethernet_allocator *const allocator = nethernet_runtime_allocator(runtime);
    nethernet_watch *const watch = nethernet_allocate_zeroed(allocator, sizeof(*watch), alignof(nethernet_watch));

    if (watch == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    watch->worker = nethernet_runtime_worker_at(runtime, 0);
    watch->host = nethernet_runtime_watch_host(runtime);
    watch->allocator = allocator;
    watch->handle = handle;
    watch->function = function;
    watch->user = user;

    const nethernet_status status = nethernet_watch_os_open(watch);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, watch, sizeof(*watch));

        return status;
    }

    *out_watch = watch;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_watch_set(nethernet_watch *watch, const uint32_t interest)
{
    if (watch == NULL || (interest & ~WATCH_INTEREST_MASK) != 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (interest == watch->interest) {
        return NETHERNET_STATUS_OK;
    }

    const uint32_t previous = watch->interest;

    watch->interest = interest;

    const nethernet_status status = nethernet_watch_os_apply(watch);

    if (status != NETHERNET_STATUS_OK) {
        watch->interest = previous;
    }

    return status;
}

uint32_t nethernet_watch_interest(const nethernet_watch *watch)
{
    return watch != NULL ? watch->interest : 0;
}

void nethernet_watch_destroy(nethernet_watch *watch)
{
    if (watch != NULL) {
        nethernet_watch_os_close(watch);
    }
}

void nethernet_watch_report(nethernet_watch *watch, const uint32_t ready)
{
    const uint32_t masked = ready & watch->interest;

    if (masked != 0) {
        watch->function(watch, masked, watch->user);
    }
}
