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
 * @file runtime.h
 * @brief Runtime: worker threads, event loops, timers and the memory budget that every other object lives on.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_RUNTIME_H
#define NETHERNET_RUNTIME_H

#include <stdint.h>

#include "nethernet/log/logger.h"
#include "nethernet/allocator.h"
#include "nethernet/linkage.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

/**
 * @brief Owner of the workers that run all network activity.
 *
 * With worker_count == 0 the application drives a single event loop through nethernet_runtime_poll()
 * and every callback runs inside that call. With worker_count > 0 libnethernet starts that many worker
 * threads; each object created later belongs to one worker for its whole life and its callbacks
 * run on that worker only.
 */
typedef struct nethernet_runtime nethernet_runtime;

/** @brief Largest accepted worker_count. */
#define NETHERNET_RUNTIME_WORKER_LIMIT 256u

/** @brief Runtime configuration. Initialize with nethernet_runtime_config_init(). */
typedef struct nethernet_runtime_config {
    /** @brief Number of worker threads; zero selects the caller-driven loop. Default 0. */
    uint32_t worker_count;

    /**
     * @brief Upper bound for the memory the runtime and its objects hold, in bytes.
     *
     * When reached, allocations fail with NETHERNET_STATUS_OUT_OF_MEMORY instead of growing. Zero means
     * no bound. Default 0.
     *
     * To size it, count for each session, at worst, the sum of its limits send_queue_limit_bytes,
     * receive_window_bytes, receive_message_limit_bytes and twice max_message_size, plus 512 KiB for its state.
     * That is about 8.5 MiB with the default limits; a session that is not backed up holds a small part of it.
     * A send queue full of messages of a few hundred bytes or less takes more, because each one also has a record.
     */
    uint64_t memory_budget_bytes;

    /** @brief Memory provider; null selects the C library. Copied at creation. Default null. */
    const nethernet_allocator *allocator;

    /**
     * @brief Logger that receives the records of the runtime and of every object it owns; null for none. Default
     *        null.
     *
     * The records go to the categories net.runtime, net.listener, net.session, net.lan, net.xbox and
     * net.dial. Workers write from their own threads. The logger must outlive the runtime.
     */
    nethernet_log_logger *logger;
} nethernet_runtime_config;

/** @brief Counters describing a runtime. */
typedef struct nethernet_runtime_metrics {
    uint32_t worker_count;        /**< Worker threads; zero in caller-driven mode. */
    uint64_t memory_in_use_bytes; /**< Memory currently held from the provider. */
    uint64_t memory_peak_bytes;   /**< Highest value of memory_in_use_bytes so far. */
    uint64_t memory_refusals;     /**< Allocations refused by the memory budget. */
    uint64_t tasks_executed;      /**< Cross-thread requests executed by the workers. */
} nethernet_runtime_metrics;

/**
 * @brief Fills a configuration with the documented defaults.
 *
 * @param config Configuration to initialize.
 */
NETHERNET_API void nethernet_runtime_config_init(nethernet_runtime_config *config);

/**
 * @brief Creates a runtime and, when worker_count > 0, starts its worker threads.
 *
 * @param config      Configuration; read during the call only.
 * @param out_runtime Receives the runtime, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY,
 *         NETHERNET_STATUS_CRYPTO_FAILURE or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_runtime_create(const nethernet_runtime_config *config,
                                                                            nethernet_runtime **out_runtime);

/**
 * @brief Stops the workers, waits for them to finish and frees the runtime.
 *
 * Work still queued runs on the calling thread during the call, and what is in progress ends: sessions and dials close
 * with NETHERNET_CLOSE_LOCAL or NETHERNET_CLOSE_SIGNALING_FAILED, scans and queries report NETHERNET_STATUS_CLOSED. So
 * they may still call back. Close listeners and accounts before; they are not freed here.
 *
 * @param runtime Runtime to destroy; null is ignored.
 * @note Must not be called from a libnethernet callback.
 */
NETHERNET_API void nethernet_runtime_destroy(nethernet_runtime *runtime);

/**
 * @brief Runs one iteration of the caller-driven loop.
 *
 * Waits up to @p timeout_ms for network events, expired timers or queued requests, then processes
 * everything that is ready. Callbacks run inside this call.
 *
 * @param runtime    Runtime created with worker_count == 0.
 * @param timeout_ms Longest wait in milliseconds; zero processes only what is already pending.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE when the runtime has worker threads, or
 *         NETHERNET_STATUS_SYSTEM_FAILURE.
 * @note Call from one thread only.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_runtime_poll(nethernet_runtime *runtime,
                                                                          uint32_t timeout_ms);

/**
 * @brief Makes a nethernet_runtime_poll() in progress, or the next one, return promptly.
 *
 * @param runtime Caller-driven runtime; ignored for a runtime with workers.
 * @note Thread-safe; several calls before a poll return it once.
 */
NETHERNET_API void nethernet_runtime_wake(nethernet_runtime *runtime);

/** @brief Returns the monotonic time in milliseconds that timers use. Thread-safe. */
NETHERNET_API uint64_t nethernet_runtime_now_ms(const nethernet_runtime *runtime);

/**
 * @brief Reads the runtime counters.
 *
 * @param runtime     Runtime to inspect.
 * @param out_metrics Receives the counters.
 * @note Thread-safe. Counters are read without a common snapshot and may be slightly inconsistent.
 */
NETHERNET_API void nethernet_runtime_read_metrics(const nethernet_runtime *runtime,
                                                  nethernet_runtime_metrics *out_metrics);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_RUNTIME_H */
