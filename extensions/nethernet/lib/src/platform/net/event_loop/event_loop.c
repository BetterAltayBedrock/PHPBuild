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
 * @file event_loop.c
 * @brief Per-worker event loop: record management and deferred release.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/net/event_loop/event_loop.h"

#include <stdalign.h>
#include <stddef.h>

#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_os.h"
#include "platform/net/network_stack/network_stack.h"

static void event_loop_release_retired(nethernet_event_loop *loop)
{
    while (loop->retired != NULL) {
        nethernet_event_loop_retirement *retirement = loop->retired;
        loop->retired = retirement->next;
        retirement->release(retirement);
    }
}

nethernet_status nethernet_event_loop_create(const nethernet_allocator *allocator, nethernet_event_loop **out_loop)
{
    if (!nethernet_allocator_is_valid(allocator) || out_loop == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_loop = NULL;
    nethernet_event_loop *loop = nethernet_allocate_zeroed(allocator, sizeof(*loop), alignof(nethernet_event_loop));

    if (loop == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    loop->allocator = *allocator;
    nethernet_atomic_u32_store(&loop->wake_pending, 0);
    nethernet_status status = nethernet_network_stack_acquire();

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, loop, sizeof(*loop));

        return status;
    }

    status = nethernet_event_loop_os_create(loop);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_network_stack_release();
        nethernet_release(allocator, loop, sizeof(*loop));

        return status;
    }

    *out_loop = loop;

    return NETHERNET_STATUS_OK;
}

void nethernet_event_loop_destroy(nethernet_event_loop *loop)
{
    if (loop == NULL) {
        return;
    }

    nethernet_event_loop_os_drain(loop);
    event_loop_release_retired(loop);
    nethernet_event_loop_os_destroy(loop);
    nethernet_network_stack_release();
    const nethernet_allocator allocator = loop->allocator;
    nethernet_release(&allocator, loop, sizeof(*loop));
}

void nethernet_event_loop_prepare_wait(nethernet_event_loop *loop)
{
    /* A full barrier: the owner's following queue checks must not be ordered before this reset. */
    nethernet_atomic_u32_exchange(&loop->wake_pending, 0);
}

nethernet_status nethernet_event_loop_wait(nethernet_event_loop *loop, const uint32_t timeout_ms)
{
    /* Cleared before waiting: a wake-up queued earlier still ends this wait, a later one queues again. */
    nethernet_atomic_u32_store(&loop->wake_pending, 0);
    const nethernet_status status = nethernet_event_loop_os_wait(loop, timeout_ms);
    event_loop_release_retired(loop);

    return status;
}

void nethernet_event_loop_wake(nethernet_event_loop *loop)
{
    if (nethernet_atomic_u32_exchange(&loop->wake_pending, 1) == 0) {
        nethernet_event_loop_os_wake(loop);
    }
}

void nethernet_event_loop_retire(nethernet_event_loop *loop, nethernet_event_loop_retirement *retirement)
{
    retirement->next = loop->retired;
    loop->retired = retirement;
}

const nethernet_allocator *nethernet_event_loop_allocator(const nethernet_event_loop *loop)
{
    return &loop->allocator;
}
