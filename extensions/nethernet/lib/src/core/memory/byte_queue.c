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
 * @file byte_queue.c
 * @brief FIFO of bytes stored in chunks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/memory/byte_queue.h"

#include <stdalign.h>
#include <string.h>

#include "core/base/checked_size.h"
#include "core/memory/allocation.h"

struct nethernet_byte_chunk {
    nethernet_byte_chunk *next;
    size_t capacity;
    size_t start;
    size_t end;
    alignas(16) uint8_t data[];
};

void nethernet_byte_queue_init(nethernet_byte_queue *queue, const nethernet_allocator *allocator, const size_t limit)
{
    *queue = (nethernet_byte_queue){.allocator = *allocator, .limit = limit};
}

void nethernet_byte_queue_set_limit(nethernet_byte_queue *queue, const size_t limit)
{
    queue->limit = limit;
}

static nethernet_byte_chunk *byte_queue_new_chunk(nethernet_byte_queue *queue, const size_t capacity)
{
    size_t total = 0;

    if (!nethernet_size_add(sizeof(nethernet_byte_chunk), capacity, &total)) {
        return NULL;
    }

    nethernet_byte_chunk *chunk = nethernet_allocate(&queue->allocator, total, alignof(nethernet_byte_chunk));

    if (chunk != NULL) {
        *chunk = (nethernet_byte_chunk){.next = NULL, .capacity = capacity, .start = 0, .end = 0};
    }

    return chunk;
}

nethernet_status nethernet_byte_queue_push(nethernet_byte_queue *queue, const void *data, const size_t size)
{
    if (size == 0) {
        return NETHERNET_STATUS_OK;
    }

    size_t total = 0;

    if (!nethernet_size_add(queue->size, size, &total) || (queue->limit != 0 && total > queue->limit)) {
        return NETHERNET_STATUS_WOULD_BLOCK;
    }

    nethernet_byte_chunk *last = queue->last;
    const size_t tail_room = last != NULL ? last->capacity - last->end : 0;
    const size_t in_tail = size < tail_room ? size : tail_room;
    const size_t remainder = size - in_tail;
    nethernet_byte_chunk *extra = NULL;

    /* The new chunk is obtained before anything is copied, so a refusal leaves the queue unchanged. */
    if (remainder != 0) {
        extra = byte_queue_new_chunk(queue,
                                     remainder > NETHERNET_BYTE_QUEUE_CHUNK_SIZE ? remainder
                                                                                 : NETHERNET_BYTE_QUEUE_CHUNK_SIZE);

        if (extra == NULL) {
            return NETHERNET_STATUS_OUT_OF_MEMORY;
        }
    }

    const uint8_t *bytes = data;

    if (in_tail != 0) {
        memcpy(last->data + last->end, bytes, in_tail);
        last->end += in_tail;
    }

    if (extra != NULL) {
        memcpy(extra->data, bytes + in_tail, remainder);
        extra->end = remainder;

        if (last != NULL) {
            last->next = extra;
        } else {
            queue->first = extra;
        }

        queue->last = extra;
    }

    queue->size = total;

    return NETHERNET_STATUS_OK;
}

const uint8_t *nethernet_byte_queue_front(const nethernet_byte_queue *queue, size_t *out_length)
{
    const nethernet_byte_chunk *first = queue->first;

    if (first == NULL) {
        *out_length = 0;

        return NULL;
    }

    *out_length = first->end - first->start;

    return first->data + first->start;
}

static void byte_queue_release_chunk(nethernet_byte_queue *queue, nethernet_byte_chunk *chunk)
{
    nethernet_release(&queue->allocator, chunk, sizeof(nethernet_byte_chunk) + chunk->capacity);
}

void nethernet_byte_queue_consume(nethernet_byte_queue *queue, size_t size)
{
    while (size != 0 && queue->first != NULL) {
        nethernet_byte_chunk *first = queue->first;
        const size_t available = first->end - first->start;
        const size_t taken = size < available ? size : available;
        first->start += taken;
        queue->size -= taken;
        size -= taken;

        if (first->start == first->end) {
            queue->first = first->next;

            if (queue->first == NULL) {
                queue->last = NULL;
            }

            byte_queue_release_chunk(queue, first);
        }
    }
}

size_t nethernet_byte_queue_size(const nethernet_byte_queue *queue)
{
    return queue->size;
}

void nethernet_byte_queue_dispose(nethernet_byte_queue *queue)
{
    while (queue->first != NULL) {
        nethernet_byte_chunk *next = queue->first->next;
        byte_queue_release_chunk(queue, queue->first);
        queue->first = next;
    }

    queue->last = NULL;
    queue->size = 0;
}
