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
 * @file name_resolver.c
 * @brief Resolves host names on a helper thread and reports to the requesting worker.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/runtime/name_resolver/name_resolver.h"

#include <string.h>

#include "core/base/container_of.h"
#include "core/concurrency/atomic.h"
#include "core/concurrency/mpsc_queue.h"
#include "core/concurrency/thread/thread.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/text_builder.h"
#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop.h"
#include "platform/runtime/name_resolver/name_resolver_os.h"

#define RESOLVER_VALUE_NETHERNET_DNS "nethernet-dns"

/* Parts that turn a host literal into the text the address parser takes. */
#define LOOKUP_IPV6_OPEN  "["
#define LOOKUP_IPV6_CLOSE "]"
#define LOOKUP_ANY_PORT   ":0"

struct nethernet_name_resolver {
    nethernet_mpsc_queue queue;
    const nethernet_allocator *allocator;
    nethernet_event_loop *loop;
    nethernet_thread *thread;
    nethernet_atomic_u32 stopping;
};

struct nethernet_name_lookup {
    nethernet_worker_task task;
    const nethernet_allocator *allocator;
    nethernet_worker *worker;
    nethernet_name_lookup_handler handler;
    void *context;
    nethernet_atomic_u32 cancelled;
    uint16_t port;
    nethernet_status status;
    size_t count;
    nethernet_address addresses[NETHERNET_NAME_LOOKUP_ADDRESS_LIMIT];
    char host[NETHERNET_NAME_LOOKUP_HOST_LIMIT + 1];
};

static void lookup_complete(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_name_lookup *lookup = NETHERNET_CONTAINER_OF(task, nethernet_name_lookup, task);

    if (nethernet_atomic_u32_load(&lookup->cancelled) == 0) {
        lookup->handler(lookup->context, lookup->status,
                        lookup->status == NETHERNET_STATUS_OK ? lookup->addresses : NULL,
                        lookup->status == NETHERNET_STATUS_OK ? lookup->count : 0);
    }

    nethernet_release(lookup->allocator, lookup, sizeof(*lookup));
}

static bool lookup_contains(const nethernet_name_lookup *lookup, const size_t count, const nethernet_address *address)
{
    for (size_t index = 0; index < count; ++index) {
        if (nethernet_address_equal(&lookup->addresses[index], address)) {
            return true;
        }
    }

    return false;
}

static void lookup_remove_duplicates(nethernet_name_lookup *lookup)
{
    size_t kept = 0;

    for (size_t index = 0; index < lookup->count; ++index) {
        if (!lookup_contains(lookup, kept, &lookup->addresses[index])) {
            lookup->addresses[kept++] = lookup->addresses[index];
        }
    }

    lookup->count = kept;
}

static void lookup_resolve(nethernet_name_lookup *lookup)
{
    if (nethernet_atomic_u32_load(&lookup->cancelled) != 0) {
        lookup->status = NETHERNET_STATUS_CLOSED;

        return;
    }

    lookup->status = nethernet_name_resolver_os_lookup(lookup->host, lookup->port, lookup->addresses,
                                                       NETHERNET_NAME_LOOKUP_ADDRESS_LIMIT, &lookup->count);
    lookup_remove_duplicates(lookup);
}

static void resolver_post_back(nethernet_name_lookup *lookup)
{
    lookup->task.run = lookup_complete;
    nethernet_worker_post(lookup->worker, &lookup->task);
}

static void resolver_thread_entry(void *argument)
{
    nethernet_name_resolver *resolver = argument;

    while (nethernet_atomic_u32_load(&resolver->stopping) == 0) {
        nethernet_event_loop_prepare_wait(resolver->loop);
        nethernet_mpsc_node *node = nethernet_mpsc_queue_pop(&resolver->queue);

        if (node == NULL) {
            const uint32_t timeout = nethernet_mpsc_queue_is_empty(&resolver->queue) ? NETHERNET_EVENT_LOOP_WAIT_FOREVER
                                                                                     : 1;
            (void)nethernet_event_loop_wait(resolver->loop, timeout);

            continue;
        }

        nethernet_name_lookup *lookup = NETHERNET_CONTAINER_OF(node, nethernet_name_lookup, task.node);
        lookup_resolve(lookup);
        resolver_post_back(lookup);
    }
}

nethernet_status nethernet_name_resolver_create(const nethernet_allocator *allocator,
                                                nethernet_name_resolver **out_resolver)
{
    *out_resolver = NULL;
    nethernet_name_resolver *resolver = nethernet_allocate_zeroed(allocator, sizeof(*resolver),
                                                                  _Alignof(nethernet_name_resolver));

    if (resolver == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    resolver->allocator = allocator;
    nethernet_mpsc_queue_init(&resolver->queue);
    nethernet_atomic_u32_store(&resolver->stopping, 0);
    nethernet_status status = nethernet_event_loop_create(allocator, &resolver->loop);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_thread_start(allocator, RESOLVER_VALUE_NETHERNET_DNS, resolver_thread_entry, resolver,
                                        &resolver->thread);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_event_loop_destroy(resolver->loop);
        nethernet_release(allocator, resolver, sizeof(*resolver));

        return status;
    }

    *out_resolver = resolver;

    return NETHERNET_STATUS_OK;
}

void nethernet_name_resolver_destroy(nethernet_name_resolver *resolver)
{
    if (resolver == NULL) {
        return;
    }

    nethernet_atomic_u32_store(&resolver->stopping, 1);
    nethernet_event_loop_wake(resolver->loop);
    nethernet_thread_join(resolver->thread);

    while (!nethernet_mpsc_queue_is_empty(&resolver->queue)) {
        nethernet_mpsc_node *node = nethernet_mpsc_queue_pop(&resolver->queue);

        if (node != NULL) {
            nethernet_name_lookup *lookup = NETHERNET_CONTAINER_OF(node, nethernet_name_lookup, task.node);
            lookup->status = NETHERNET_STATUS_CLOSED;
            resolver_post_back(lookup);
        }
    }

    nethernet_event_loop_destroy(resolver->loop);
    nethernet_release(resolver->allocator, resolver, sizeof(*resolver));
}

/* Address literals need no lookup; they are reported through the same worker task. */
static bool lookup_parse_literal(nethernet_name_lookup *lookup)
{
    nethernet_address address;
    char text[NETHERNET_NAME_LOOKUP_HOST_LIMIT + sizeof(LOOKUP_IPV6_OPEN LOOKUP_IPV6_CLOSE LOOKUP_ANY_PORT)];
    nethernet_text_builder builder;
    const bool ipv6 = strchr(lookup->host, ':') != NULL;

    nethernet_text_builder_init(&builder, text, sizeof(text));
    nethernet_text_builder_append_string(&builder, ipv6 ? LOOKUP_IPV6_OPEN : "");
    nethernet_text_builder_append(&builder, lookup->host, NETHERNET_ARRAY_TEXT_LENGTH(lookup->host));
    nethernet_text_builder_append_string(&builder, ipv6 ? LOOKUP_IPV6_CLOSE LOOKUP_ANY_PORT : LOOKUP_ANY_PORT);

    if (!nethernet_text_builder_finish(&builder) || nethernet_address_parse(text, &address) != NETHERNET_STATUS_OK) {
        return false;
    }

    address.port = lookup->port;
    lookup->addresses[0] = address;
    lookup->count = 1;
    lookup->status = NETHERNET_STATUS_OK;

    return true;
}

nethernet_status nethernet_name_lookup_start(nethernet_name_resolver *resolver, nethernet_worker *worker,
                                             const char *host, const uint16_t port,
                                             const nethernet_name_lookup_handler handler, void *context,
                                             nethernet_name_lookup **out_lookup)
{
    *out_lookup = NULL;
    const size_t size = host != NULL ? nethernet_bounded_length(host, NETHERNET_TEXT_LIMIT) : 0;

    if (resolver == NULL || worker == NULL || handler == NULL || size == 0 || size > NETHERNET_NAME_LOOKUP_HOST_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_name_lookup *lookup =
        nethernet_allocate_zeroed(resolver->allocator, sizeof(*lookup), _Alignof(nethernet_name_lookup));

    if (lookup == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    lookup->allocator = resolver->allocator;
    lookup->worker = worker;
    lookup->handler = handler;
    lookup->context = context;
    lookup->port = port;
    nethernet_atomic_u32_store(&lookup->cancelled, 0);
    memcpy(lookup->host, host, size + 1);
    *out_lookup = lookup;

    if (lookup_parse_literal(lookup)) {
        resolver_post_back(lookup);

        return NETHERNET_STATUS_OK;
    }

    nethernet_mpsc_queue_push(&resolver->queue, &lookup->task.node);
    nethernet_event_loop_wake(resolver->loop);

    return NETHERNET_STATUS_OK;
}

void nethernet_name_lookup_cancel(nethernet_name_lookup *lookup)
{
    nethernet_atomic_u32_store(&lookup->cancelled, 1);
}

const nethernet_address *nethernet_name_lookup_pick(const nethernet_address *addresses, const size_t count,
                                                    const nethernet_address_family family)
{
    for (size_t index = 0; index < count; ++index) {
        if (addresses[index].family == family || family == NETHERNET_ADDRESS_IPV6) {
            return &addresses[index];
        }
    }

    return NULL;
}
