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
 * @file mpsc_queue.h
 * @brief Intrusive lock-free queue with many producers and one consumer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_CONCURRENCY_MPSC_QUEUE_H
#define NETHERNET_CORE_CONCURRENCY_MPSC_QUEUE_H

#include <stdalign.h>
#include <stdbool.h>

#include "core/concurrency/atomic.h"

/** @brief Link embedded in every queued element. */
typedef struct nethernet_mpsc_node {
    nethernet_atomic_pointer next; /**< Next element; managed by the queue. */
} nethernet_mpsc_node;

/**
 * @brief Queue state.
 *
 * Pushing is wait-free and may happen from any thread; popping is reserved to one consumer
 * thread. Producers and the consumer touch separate cache lines.
 */
typedef struct nethernet_mpsc_queue {
    alignas(64) nethernet_atomic_pointer head; /**< Last pushed element; written by producers. */
    alignas(64) nethernet_mpsc_node *tail;     /**< Next element to pop; owned by the consumer. */
    nethernet_mpsc_node stub;                  /**< Placeholder that keeps the queue non-empty internally. */
} nethernet_mpsc_queue;

/**
 * @brief Initializes an empty queue.
 *
 * @param queue Queue to initialize; must not move afterwards.
 */
void nethernet_mpsc_queue_init(nethernet_mpsc_queue *queue);

/**
 * @brief Appends an element.
 *
 * @param queue Queue.
 * @param node  Link of the element; must not be queued already.
 * @note Thread-safe.
 */
void nethernet_mpsc_queue_push(nethernet_mpsc_queue *queue, nethernet_mpsc_node *node);

/**
 * @brief Removes the oldest element.
 *
 * @param queue Queue.
 * @return Link of the removed element, or null when the queue is empty or a producer is between the
 *         two steps of its push; in that case the producer completes its push shortly and the
 *         element is returned by a later call.
 * @note Consumer thread only.
 */
nethernet_mpsc_node *nethernet_mpsc_queue_pop(nethernet_mpsc_queue *queue);

/**
 * @brief Reports whether nothing has been pushed since the queue was last drained.
 *
 * @param queue Queue.
 * @return True when the queue holds no element.
 * @note Consumer thread only.
 */
bool nethernet_mpsc_queue_is_empty(const nethernet_mpsc_queue *queue);

#endif /* NETHERNET_CORE_CONCURRENCY_MPSC_QUEUE_H */
