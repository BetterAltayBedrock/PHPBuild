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
 * @file runtime_access.h
 * @brief Access to the internals of a runtime for the components that live on it.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_RUNTIME_ACCESS_H
#define NETHERNET_PLATFORM_RUNTIME_RUNTIME_ACCESS_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/runtime.h"
#include "core/log/log_categories.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/watch/watch_host.h"
#include "platform/runtime/worker.h"

/** @brief Returns the number of workers; one in caller-driven mode. */
uint32_t nethernet_runtime_loop_count(const nethernet_runtime *runtime);

/**
 * @brief Returns a worker by position.
 *
 * @param runtime Runtime.
 * @param index   Position below nethernet_runtime_loop_count().
 * @return Worker, or null when @p index is out of range.
 */
nethernet_worker *nethernet_runtime_worker_at(const nethernet_runtime *runtime, uint32_t index);

/** @brief Returns the provider that charges the runtime memory budget. */
const nethernet_allocator *nethernet_runtime_allocator(const nethernet_runtime *runtime);

/**
 * @brief Returns the name resolver of the runtime, starting its thread on first use. Any thread.
 *
 * @param runtime Runtime.
 * @return Resolver, or null when it cannot be started or the runtime is being destroyed.
 */
nethernet_name_resolver *nethernet_runtime_name_resolver(nethernet_runtime *runtime);

/** @brief Returns a log category of the runtime; null without a logger. */
nethernet_log_category *nethernet_runtime_log_category(const nethernet_runtime *runtime, nethernet_log_category_id id);

/** @brief Returns true for a runtime driven by nethernet_runtime_poll(). */
bool nethernet_runtime_caller_driven(const nethernet_runtime *runtime);

/** @brief Returns the slot of the platform state shared by the watches, created by the first one. */
nethernet_watch_host **nethernet_runtime_watch_host(nethernet_runtime *runtime);

#endif /* NETHERNET_PLATFORM_RUNTIME_RUNTIME_ACCESS_H */
