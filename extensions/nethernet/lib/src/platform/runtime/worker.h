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
 * @file worker.h
 * @brief Worker: one event loop, one timer wheel and one mailbox, run by one thread.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_WORKER_H
#define NETHERNET_PLATFORM_RUNTIME_WORKER_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "core/log/log_categories.h"
#include "core/timing/timer_wheel.h"
#include "platform/net/event_loop/event_loop.h"
#include "platform/runtime/worker_operation.h"
#include "platform/runtime/worker_task.h"

/** @brief Tasks executed per loop iteration before network events are checked again. */
#define NETHERNET_WORKER_TASK_BATCH 4096u

/**
 * @brief Creates a worker that is not yet running.
 *
 * @param allocator  Provider of the worker and its loop; must outlive the worker.
 * @param log        Log categories shared with the runtime; must outlive the worker.
 * @param index      Position of the worker in its runtime, used in its thread name.
 * @param out_worker Receives the worker, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_worker_create(const nethernet_allocator *allocator, const nethernet_log_categories *log,
                                         uint32_t index, nethernet_worker **out_worker);

/**
 * @brief Starts a thread that runs the worker until nethernet_worker_stop().
 *
 * @param worker Worker that has no thread.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_worker_start(nethernet_worker *worker);

/**
 * @brief Stops the worker thread and waits for it; does nothing without a thread.
 *
 * @param worker Worker.
 */
void nethernet_worker_stop(nethernet_worker *worker);

/**
 * @brief Runs one batch of queued tasks on the calling thread, without waiting for events or timers.
 *
 * @param worker Worker that is not running.
 * @return True when a task ran, so more may be queued on this or another worker.
 */
bool nethernet_worker_drain(nethernet_worker *worker);

/**
 * @brief Frees a worker that is not running. Tasks still queued are not executed; see nethernet_worker_drain().
 *
 * @param worker Worker; null is ignored.
 */
void nethernet_worker_destroy(nethernet_worker *worker);

/**
 * @brief Runs one iteration: waits for events, fires expired timers and executes queued tasks.
 *
 * The wait ends early when a timer is due or a task is posted.
 *
 * @param worker     Worker without its own thread.
 * @param timeout_ms Longest wait.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_worker_run_once(nethernet_worker *worker, uint32_t timeout_ms);

/**
 * @brief Queues a task for execution on the worker.
 *
 * @param worker Worker.
 * @param task   Task with its run function set; must not be queued already.
 * @note Thread-safe.
 */
void nethernet_worker_post(nethernet_worker *worker, nethernet_worker_task *task);

/**
 * @brief Lists an operation that started, so that it ends with the runtime. Worker thread only.
 *
 * @param worker    Worker.
 * @param operation Operation, zeroed or taken off the list before.
 * @param abort     Ends the operation; may start others.
 */
void nethernet_worker_track(nethernet_worker *worker, nethernet_worker_operation *operation,
                            void (*abort)(nethernet_worker_operation *operation));

/** @brief Takes an operation that ended off the list; does nothing when it is not listed. Worker thread only. */
void nethernet_worker_untrack(nethernet_worker *worker, nethernet_worker_operation *operation);

/**
 * @brief Ends every listed operation on the calling thread, with those that start meanwhile.
 *
 * @param worker Worker that is not running.
 * @return True when there was one.
 */
bool nethernet_worker_abort_operations(nethernet_worker *worker);

/** @brief Returns true when called from the thread currently running the worker. */
bool nethernet_worker_is_current(const nethernet_worker *worker);

/** @brief Returns the event loop of the worker. */
nethernet_event_loop *nethernet_worker_loop(const nethernet_worker *worker);

/** @brief Returns the timer wheel of the worker; worker thread only. */
nethernet_timer_wheel *nethernet_worker_timers(nethernet_worker *worker);

/** @brief Returns the time of the timer wheel, in milliseconds of the monotonic clock. */
uint64_t nethernet_worker_now_ms(const nethernet_worker *worker);

/** @brief Returns a log category of the worker; null without a logger. */
nethernet_log_category *nethernet_worker_log_category(const nethernet_worker *worker, nethernet_log_category_id id);

/** @brief Returns the number of tasks executed so far. Thread-safe. */
uint64_t nethernet_worker_tasks_executed(const nethernet_worker *worker);

#endif /* NETHERNET_PLATFORM_RUNTIME_WORKER_H */
