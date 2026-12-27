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
 * @file byte_queue.h
 * @brief FIFO of bytes stored in chunks, used for stream send queues.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_MEMORY_BYTE_QUEUE_H
#define NETHERNET_CORE_MEMORY_BYTE_QUEUE_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Default capacity of a chunk; larger pushes get a chunk of their own size. */
#define NETHERNET_BYTE_QUEUE_CHUNK_SIZE ((size_t)4096)

/** @brief Block of queued bytes. */
typedef struct nethernet_byte_chunk nethernet_byte_chunk;

/** @brief Queue of bytes; not synchronized. */
typedef struct nethernet_byte_queue {
    nethernet_allocator allocator; /**< Provider of the chunks. */
    nethernet_byte_chunk *first;   /**< Oldest chunk. */
    nethernet_byte_chunk *last;    /**< Newest chunk. */
    size_t size;                   /**< Bytes queued. */
    size_t limit;                  /**< Most bytes accepted; zero for no limit. */
} nethernet_byte_queue;

/**
 * @brief Initializes an empty queue.
 *
 * @param queue     Queue to initialize.
 * @param allocator Provider of the chunks; copied.
 * @param limit     Most bytes the queue accepts; zero for no limit.
 */
void nethernet_byte_queue_init(nethernet_byte_queue *queue, const nethernet_allocator *allocator, size_t limit);

/**
 * @brief Changes the most bytes the queue accepts; bytes already queued stay.
 *
 * @param queue Queue.
 * @param limit New limit; zero for no limit.
 */
void nethernet_byte_queue_set_limit(nethernet_byte_queue *queue, size_t limit);

/**
 * @brief Appends a copy of @p size bytes, entirely or not at all.
 *
 * @param queue Queue.
 * @param data  Bytes to copy; may be null when @p size is zero.
 * @param size  Number of bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_WOULD_BLOCK when the limit would be exceeded or
 *         NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_byte_queue_push(nethernet_byte_queue *queue, const void *data, size_t size);

/**
 * @brief Returns the oldest contiguous run of queued bytes.
 *
 * @param queue      Queue.
 * @param out_length Receives the length of the run; zero when the queue is empty.
 * @return First byte of the run, or null when the queue is empty.
 */
const uint8_t *nethernet_byte_queue_front(const nethernet_byte_queue *queue, size_t *out_length);

/**
 * @brief Removes bytes from the front; removing more than queued empties the queue.
 *
 * @param queue Queue.
 * @param size  Number of bytes.
 */
void nethernet_byte_queue_consume(nethernet_byte_queue *queue, size_t size);

/** @brief Returns the number of queued bytes. */
size_t nethernet_byte_queue_size(const nethernet_byte_queue *queue);

/**
 * @brief Releases every chunk.
 *
 * @param queue Queue; empty and reusable afterwards.
 */
void nethernet_byte_queue_dispose(nethernet_byte_queue *queue);

#endif /* NETHERNET_CORE_MEMORY_BYTE_QUEUE_H */
