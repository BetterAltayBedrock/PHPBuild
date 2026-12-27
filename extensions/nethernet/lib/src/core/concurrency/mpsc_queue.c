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
 * @file mpsc_queue.c
 * @brief Intrusive lock-free queue with many producers and one consumer.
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
