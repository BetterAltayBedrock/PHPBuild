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
 * @file runtime.c
 * @brief Runtime: memory budget, logger and the set of workers.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/runtime.h"

#include <stdalign.h>

#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "core/memory/default_allocator.h"
#include "core/memory/memory_budget.h"
#include "core/memory/metered_allocator.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/runtime_access.h"

/* Rounds of queued tasks run while a runtime is destroyed; ends tasks that keep posting others. */
#define RUNTIME_DRAIN_ROUNDS 256u

struct nethernet_runtime {
    nethernet_allocator provider;
    nethernet_memory_budget budget;
    nethernet_metered_allocator metered;
    nethernet_log_categories log;
    uint32_t worker_count;
    uint32_t loop_count;
    uint32_t worker_slots;
    nethernet_worker **workers;
    nethernet_atomic_pointer resolver;
    bool closing;
    nethernet_watch_host *watch_host;
};

void nethernet_runtime_config_init(nethernet_runtime_config *config)
{
    if (config == NULL) {
        return;
    }

    *config = (nethernet_runtime_config){
        .worker_count = 0,
        .memory_budget_bytes = 0,
        .allocator = NULL,
        .logger = NULL,
    };
}

static bool runtime_config_is_valid(const nethernet_runtime_config *config)
{
    if (config->worker_count > NETHERNET_RUNTIME_WORKER_LIMIT) {
        return false;
    }

    return config->allocator == NULL || nethernet_allocator_is_valid(config->allocator);
}

/* Queued tasks own their records, and so may the tasks they post in turn. What they start, and what was in progress,
 * ends at once: no timer runs any more, and the loops would wait for its sockets. */
static void runtime_drain(const nethernet_runtime *runtime)
{
    bool pending = true;

    for (uint32_t round = 0; round < RUNTIME_DRAIN_ROUNDS && pending; round++) {
        pending = false;

        for (uint32_t index = 0; index < runtime->loop_count; index++) {
            pending = nethernet_worker_drain(runtime->workers[index]) || pending;
            pending = nethernet_worker_abort_operations(runtime->workers[index]) || pending;
        }
    }
}

static void runtime_release(nethernet_runtime *runtime)
{
    const nethernet_allocator *allocator = nethernet_metered_allocator_interface(&runtime->metered);

    if (runtime->workers != NULL) {
        for (uint32_t index = 0; index < runtime->loop_count; index++) {
            nethernet_worker_stop(runtime->workers[index]);
        }

        /* No worker uses the resolver any more; it hands its unfinished lookups back to their workers. */
        runtime->closing = true;
        nethernet_name_resolver_destroy(nethernet_atomic_pointer_load(&runtime->resolver));
        runtime_drain(runtime);

        for (uint32_t index = 0; index < runtime->loop_count; index++) {
            nethernet_worker_destroy(runtime->workers[index]);
        }

        nethernet_release(allocator, runtime->workers, sizeof(*runtime->workers) * runtime->worker_slots);
    }

    /* The loops are gone, so no watch operation is in flight any more. */
    nethernet_watch_host_destroy(runtime->watch_host, allocator);

    nethernet_memory_budget_release(&runtime->budget, sizeof(*runtime));
    const nethernet_allocator provider = runtime->provider;
    nethernet_release(&provider, runtime, sizeof(*runtime));
}

nethernet_status nethernet_runtime_create(const nethernet_runtime_config *config, nethernet_runtime **out_runtime)
{
    if (config == NULL || out_runtime == NULL || !runtime_config_is_valid(config)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_runtime = NULL;
    const nethernet_allocator *provider = config->allocator != NULL ? config->allocator : nethernet_default_allocator();
    nethernet_runtime *runtime = nethernet_allocate_zeroed(provider, sizeof(*runtime), alignof(nethernet_runtime));

    if (runtime == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    runtime->provider = *provider;
    nethernet_memory_budget_init(&runtime->budget, config->memory_budget_bytes);
    nethernet_metered_allocator_init(&runtime->metered, provider, &runtime->budget);
    runtime->worker_count = config->worker_count;

    const nethernet_status logged = nethernet_log_categories_init(&runtime->log, config->logger);

    if (logged != NETHERNET_STATUS_OK) {
        nethernet_release(provider, runtime, sizeof(*runtime));

        return logged;
    }

    /* The record itself is charged so the budget covers every byte the runtime holds. */
    if (!nethernet_memory_budget_reserve(&runtime->budget, sizeof(*runtime))) {
        nethernet_release(provider, runtime, sizeof(*runtime));

        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    const nethernet_allocator *allocator = nethernet_metered_allocator_interface(&runtime->metered);
    const uint32_t loop_count = config->worker_count > 0 ? config->worker_count : 1;
    runtime->workers = nethernet_allocate_zeroed(allocator, sizeof(*runtime->workers) * loop_count, alignof(void *));

    if (runtime->workers == NULL) {
        runtime_release(runtime);

        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    runtime->worker_slots = loop_count;

    nethernet_status status = NETHERNET_STATUS_OK;

    for (uint32_t index = 0; index < loop_count; index++) {
        status = nethernet_worker_create(allocator, &runtime->log, index, &runtime->workers[index]);

        if (status != NETHERNET_STATUS_OK) {
            break;
        }

        runtime->loop_count = index + 1;
    }

    for (uint32_t index = 0; index < runtime->loop_count && status == NETHERNET_STATUS_OK && config->worker_count > 0;
         index++) {
        status = nethernet_worker_start(runtime->workers[index]);
    }

    if (status != NETHERNET_STATUS_OK) {
        runtime_release(runtime);

        return status;
    }

    NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(runtime, NETHERNET_LOG_RUNTIME),
                         NETHERNET_LOG_LEVEL_INFO, "runtime started",
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_WORKERS, runtime->worker_count),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_MEMORY_BUDGET, config->memory_budget_bytes));
    *out_runtime = runtime;

    return NETHERNET_STATUS_OK;
}

void nethernet_runtime_destroy(nethernet_runtime *runtime)
{
    if (runtime == NULL) {
        return;
    }

    NETHERNET_LOG_MESSAGE(nethernet_runtime_log_category(runtime, NETHERNET_LOG_RUNTIME),
                          NETHERNET_LOG_LEVEL_INFO, "runtime stopping");
    runtime_release(runtime);
}

nethernet_status nethernet_runtime_poll(nethernet_runtime *runtime, const uint32_t timeout_ms)
{
    if (runtime == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (runtime->worker_count > 0) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    return nethernet_worker_run_once(runtime->workers[0], timeout_ms);
}

void nethernet_runtime_wake(nethernet_runtime *runtime)
{
    if (runtime != NULL && runtime->worker_count == 0) {
        nethernet_event_loop_wake(nethernet_worker_loop(runtime->workers[0]));
    }
}

uint64_t nethernet_runtime_now_ms(const nethernet_runtime *runtime)
{
    (void)runtime;

    return nethernet_monotonic_clock_now_ms();
}

void nethernet_runtime_read_metrics(const nethernet_runtime *runtime, nethernet_runtime_metrics *out_metrics)
{
    if (runtime == NULL || out_metrics == NULL) {
        return;
    }

    uint64_t tasks = 0;

    for (uint32_t index = 0; index < runtime->loop_count; index++) {
        tasks += nethernet_worker_tasks_executed(runtime->workers[index]);
    }

    *out_metrics = (nethernet_runtime_metrics){
        .worker_count = runtime->worker_count,
        .memory_in_use_bytes = nethernet_memory_budget_in_use(&runtime->budget),
        .memory_peak_bytes = nethernet_memory_budget_peak(&runtime->budget),
        .memory_refusals = nethernet_memory_budget_refusals(&runtime->budget),
        .tasks_executed = tasks,
    };
}

uint32_t nethernet_runtime_loop_count(const nethernet_runtime *runtime)
{
    return runtime->loop_count;
}

nethernet_worker *nethernet_runtime_worker_at(const nethernet_runtime *runtime, const uint32_t index)
{
    return index < runtime->loop_count ? runtime->workers[index] : NULL;
}

const nethernet_allocator *nethernet_runtime_allocator(const nethernet_runtime *runtime)
{
    return nethernet_metered_allocator_interface(&runtime->metered);
}

bool nethernet_runtime_caller_driven(const nethernet_runtime *runtime)
{
    return runtime->worker_count == 0;
}

nethernet_watch_host **nethernet_runtime_watch_host(nethernet_runtime *runtime)
{
    return &runtime->watch_host;
}

nethernet_log_category *nethernet_runtime_log_category(const nethernet_runtime *runtime,
                                                       const nethernet_log_category_id id)
{
    return nethernet_log_categories_get(&runtime->log, id);
}

nethernet_name_resolver *nethernet_runtime_name_resolver(nethernet_runtime *runtime)
{
    /* Written only after every worker stopped, so the tasks run while the runtime is destroyed see it. */
    if (runtime->closing) {
        return NULL;
    }

    nethernet_name_resolver *resolver = nethernet_atomic_pointer_load(&runtime->resolver);

    if (resolver != NULL) {
        return resolver;
    }

    if (nethernet_name_resolver_create(nethernet_metered_allocator_interface(&runtime->metered), &resolver) !=
        NETHERNET_STATUS_OK) {
        return NULL;
    }

    void *expected = NULL;

    if (!nethernet_atomic_pointer_compare_exchange(&runtime->resolver, &expected, resolver)) {
        nethernet_name_resolver_destroy(resolver);

        return expected;
    }

    return resolver;
}
