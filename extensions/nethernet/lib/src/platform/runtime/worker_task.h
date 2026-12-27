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
 * @file worker_task.h
 * @brief Request queued to a worker from any thread.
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
