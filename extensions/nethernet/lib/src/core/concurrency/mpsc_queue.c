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
 * @file mpsc_queue.c
 * @brief Intrusive lock-free queue with many producers and one consumer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/concurrency/mpsc_queue.h"

#include <stddef.h>

void nethernet_mpsc_queue_init(nethernet_mpsc_queue *queue)
{
    nethernet_atomic_pointer_store(&queue->stub.next, NULL);
    nethernet_atomic_pointer_store(&queue->head, &queue->stub);
    queue->tail = &queue->stub;
}

void nethernet_mpsc_queue_push(nethernet_mpsc_queue *queue, nethernet_mpsc_node *node)
{
    nethernet_atomic_pointer_store(&node->next, NULL);
    nethernet_mpsc_node *previous = nethernet_atomic_pointer_exchange(&queue->head, node);
    nethernet_atomic_pointer_store(&previous->next, node);
}

nethernet_mpsc_node *nethernet_mpsc_queue_pop(nethernet_mpsc_queue *queue)
{
    nethernet_mpsc_node *tail = queue->tail;
    nethernet_mpsc_node *next = nethernet_atomic_pointer_load(&tail->next);

    if (tail == &queue->stub) {
        if (next == NULL) {
            return NULL;
        }

        queue->tail = next;
        tail = next;
        next = nethernet_atomic_pointer_load(&tail->next);
    }

    if (next != NULL) {
        queue->tail = next;

        return tail;
    }

    /* The tail is the last element unless a producer has swapped the head but not linked yet. */
    if (tail != nethernet_atomic_pointer_load(&queue->head)) {
        return NULL;
    }

    nethernet_mpsc_queue_push(queue, &queue->stub);
    next = nethernet_atomic_pointer_load(&tail->next);

    if (next != NULL) {
        queue->tail = next;

        return tail;
    }

    return NULL;
}

bool nethernet_mpsc_queue_is_empty(const nethernet_mpsc_queue *queue)
{
    const nethernet_mpsc_node *tail = queue->tail;

    return tail == &queue->stub && nethernet_atomic_pointer_load(&tail->next) == NULL &&
           nethernet_atomic_pointer_load(&queue->head) == &queue->stub;
}
