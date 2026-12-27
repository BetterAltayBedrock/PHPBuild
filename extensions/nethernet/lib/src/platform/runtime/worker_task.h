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
 * @file worker_task.h
 * @brief Request queued to a worker from any thread.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_WORKER_TASK_H
#define NETHERNET_PLATFORM_RUNTIME_WORKER_TASK_H

#include "core/concurrency/mpsc_queue.h"

typedef struct nethernet_worker nethernet_worker;

/**
 * @brief Task embedded in the record of the request it carries.
 *
 * The poster owns the record; the run function takes over its ownership.
 */
typedef struct nethernet_worker_task {
    nethernet_mpsc_node node; /**< Queue link; must be the first member. */

    /**
     * @brief Executes the request on the worker thread.
     *
     * @param task   This task.
     * @param worker Worker running the task.
     */
    void (*run)(struct nethernet_worker_task *task, nethernet_worker *worker);
} nethernet_worker_task;

#endif /* NETHERNET_PLATFORM_RUNTIME_WORKER_TASK_H */
