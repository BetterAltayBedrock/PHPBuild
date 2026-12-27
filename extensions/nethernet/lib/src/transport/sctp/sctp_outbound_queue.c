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
 * @file sctp_outbound_queue.c
 * @brief Outgoing user data of an association.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_outbound_queue.h"

#include "core/memory/allocation.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_serial.h"

enum { fast_retransmit_threshold = 3 };

void nethernet_sctp_outbound_queue_init(nethernet_sctp_outbound_queue *queue, const nethernet_allocator *allocator,
                                        const uint32_t initial_tsn, const size_t limit)
{
    *queue = (nethernet_sctp_outbound_queue){
        .allocator = allocator,
        .next_tsn = initial_tsn,
        .cumulative_ack = initial_tsn - 1,
        .advanced_ack = initial_tsn - 1,
        .limit = limit,
    };
    nethernet_sctp_stream_table_init(&queue->outgoing, allocator);
}

static void outbound_queue_free(const nethernet_allocator *allocator, nethernet_sctp_outbound_chunk *chunk)
{
    nethernet_release(allocator, chunk, sizeof(*chunk) + chunk->size);
}

static bool outbound_queue_expires(const nethernet_sctp_outbound_chunk *chunk)
{
    return chunk->expires_ms != NETHERNET_SCTP_NO_EXPIRY && chunk->state != NETHERNET_SCTP_CHUNK_ABANDONED;
}

static void outbound_queue_remove_head(nethernet_sctp_outbound_queue *queue)
{
    nethernet_sctp_outbound_chunk *chunk = queue->head;

    if (outbound_queue_expires(chunk)) {
        --queue->expiring_count;
    }

    if (chunk->state == NETHERNET_SCTP_CHUNK_IN_FLIGHT) {
        queue->flight_bytes -= chunk->size;
    } else if (chunk->state == NETHERNET_SCTP_CHUNK_RETRANSMIT) {
        --queue->retransmit_count;
    }

    if (queue->next_pending == chunk) {
        queue->next_pending = chunk->next;
    }

    queue->head = chunk->next;

    if (queue->head != NULL) {
        queue->head->previous = NULL;
    } else {
        queue->tail = NULL;
    }

    queue->buffered_bytes -= chunk->size;
    outbound_queue_free(queue->allocator, chunk);
}

void nethernet_sctp_outbound_queue_release(nethernet_sctp_outbound_queue *queue)
{
    while (queue->head != NULL) {
        outbound_queue_remove_head(queue);
    }

    nethernet_sctp_stream_table_release(&queue->outgoing);
}

static void outbound_queue_free_chain(const nethernet_allocator *allocator, nethernet_sctp_outbound_chunk *first)
{
    while (first != NULL) {
        nethernet_sctp_outbound_chunk *next = first->next;
        outbound_queue_free(allocator, first);
        first = next;
    }
}

/* Position inside the parts of a message that is being copied into chunks. */
typedef struct outbound_queue_cursor {
    size_t part;   /* Part being read. */
    size_t offset; /* Bytes of that part already copied. */
} outbound_queue_cursor;

static void outbound_queue_copy(const nethernet_sctp_outbound_message *message, outbound_queue_cursor *cursor,
                                uint8_t *out, const size_t size)
{
    for (size_t copied = 0; copied < size;) {
        while (message->parts[cursor->part].size == cursor->offset) {
            ++cursor->part;
            cursor->offset = 0;
        }

        const size_t available = message->parts[cursor->part].size - cursor->offset;
        const size_t step = available < size - copied ? available : size - copied;
        memcpy(out + copied, (const uint8_t *)message->parts[cursor->part].data + cursor->offset, step);
        copied += step;
        cursor->offset += step;
    }
}

nethernet_status nethernet_sctp_outbound_queue_enqueue(nethernet_sctp_outbound_queue *queue,
                                                       const nethernet_sctp_outbound_message *message,
                                                       const size_t fragment_limit)
{
    if (message->size == 0 || fragment_limit == 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (message->size > queue->limit - queue->buffered_bytes) {
        return NETHERNET_STATUS_WOULD_BLOCK;
    }

    const uint16_t ssn = message->unordered ? 0 : nethernet_sctp_stream_table_get(&queue->outgoing, message->stream);
    nethernet_sctp_outbound_chunk *first = NULL;
    nethernet_sctp_outbound_chunk *last = NULL;
    size_t offset = 0;
    outbound_queue_cursor cursor = {0};
    uint32_t tsn = queue->next_tsn;

    while (offset < message->size) {
        const size_t size = message->size - offset < fragment_limit ? message->size - offset : fragment_limit;
        nethernet_sctp_outbound_chunk *chunk =
            nethernet_allocate(queue->allocator, sizeof(*chunk) + size, _Alignof(nethernet_sctp_outbound_chunk));

        if (chunk == NULL) {
            outbound_queue_free_chain(queue->allocator, first);

            return NETHERNET_STATUS_OUT_OF_MEMORY;
        }

        uint8_t flags = message->unordered ? NETHERNET_SCTP_DATA_FLAG_UNORDERED : 0;
        flags |= offset == 0 ? NETHERNET_SCTP_DATA_FLAG_BEGIN : 0;
        flags |= offset + size == message->size ? NETHERNET_SCTP_DATA_FLAG_END : 0;
        *chunk = (nethernet_sctp_outbound_chunk){
            .previous = last,
            .expires_ms = message->expires_ms,
            .tsn = tsn++,
            .ppid = message->ppid,
            .stream = message->stream,
            .ssn = ssn,
            .max_retransmissions = message->max_retransmissions,
            .flags = flags,
            .state = NETHERNET_SCTP_CHUNK_PENDING,
            .size = size,
        };
        outbound_queue_copy(message, &cursor, chunk->data, size);

        if (last != NULL) {
            last->next = chunk;
        } else {
            first = chunk;
        }

        last = chunk;
        offset += size;
    }

    if (!message->unordered) {
        const nethernet_status status = nethernet_sctp_stream_table_set(&queue->outgoing, message->stream,
                                                                        (uint16_t)(ssn + 1));

        if (status != NETHERNET_STATUS_OK) {
            outbound_queue_free_chain(queue->allocator, first);

            return status;
        }
    }

    first->previous = queue->tail;

    if (queue->tail != NULL) {
        queue->tail->next = first;
    } else {
        queue->head = first;
    }

    queue->tail = last;
    queue->next_pending = queue->next_pending != NULL ? queue->next_pending : first;
    queue->next_tsn = tsn;
    queue->buffered_bytes += message->size;
    queue->expiring_count += message->expires_ms != NETHERNET_SCTP_NO_EXPIRY ? tsn - first->tsn : 0;

    return NETHERNET_STATUS_OK;
}

nethernet_sctp_outbound_chunk *nethernet_sctp_outbound_queue_next_retransmission(
    const nethernet_sctp_outbound_queue *queue)
{
    if (queue->retransmit_count == 0) {
        return NULL;
    }

    for (nethernet_sctp_outbound_chunk *chunk = queue->head; chunk != queue->next_pending; chunk = chunk->next) {
        if (chunk->state == NETHERNET_SCTP_CHUNK_RETRANSMIT) {
            return chunk;
        }
    }

    return NULL;
}

nethernet_sctp_outbound_chunk *nethernet_sctp_outbound_queue_next_pending(nethernet_sctp_outbound_queue *queue)
{
    for (nethernet_sctp_outbound_chunk *chunk = queue->next_pending; chunk != NULL; chunk = chunk->next) {
        if (chunk->state != NETHERNET_SCTP_CHUNK_ABANDONED) {
            return chunk;
        }
    }

    return NULL;
}

/* Abandoned chunks that were never sent still need a FORWARD TSN, so they join the sent range. */
static void outbound_queue_pass_abandoned(nethernet_sctp_outbound_queue *queue)
{
    while (queue->next_pending != NULL && queue->next_pending->state == NETHERNET_SCTP_CHUNK_ABANDONED) {
        queue->next_pending = queue->next_pending->next;
    }
}

void nethernet_sctp_outbound_queue_mark_sent(nethernet_sctp_outbound_queue *queue, nethernet_sctp_outbound_chunk *chunk,
                                             const uint64_t now_ms)
{
    if (chunk->state == NETHERNET_SCTP_CHUNK_RETRANSMIT) {
        --queue->retransmit_count;
    }

    if (chunk->state == NETHERNET_SCTP_CHUNK_PENDING) {
        queue->next_pending = chunk->next;
        outbound_queue_pass_abandoned(queue);
    }

    chunk->state = NETHERNET_SCTP_CHUNK_IN_FLIGHT;
    chunk->sent_ms = now_ms;
    chunk->misses = 0;
    chunk->transmissions = (uint16_t)(chunk->transmissions + (chunk->transmissions < UINT16_MAX ? 1 : 0));
    queue->flight_bytes += chunk->size;
}

static void outbound_queue_abandon_message(nethernet_sctp_outbound_queue *queue, nethernet_sctp_outbound_chunk *chunk)
{
    nethernet_sctp_outbound_chunk *first = chunk;

    while ((first->flags & NETHERNET_SCTP_DATA_FLAG_BEGIN) == 0 && first->previous != NULL) {
        first = first->previous;
    }

    for (nethernet_sctp_outbound_chunk *fragment = first; fragment != NULL; fragment = fragment->next) {
        if (fragment->state == NETHERNET_SCTP_CHUNK_IN_FLIGHT) {
            queue->flight_bytes -= fragment->size;
        } else if (fragment->state == NETHERNET_SCTP_CHUNK_RETRANSMIT) {
            --queue->retransmit_count;
        }

        if (outbound_queue_expires(fragment)) {
            --queue->expiring_count;
        }

        fragment->state = NETHERNET_SCTP_CHUNK_ABANDONED;

        if ((fragment->flags & NETHERNET_SCTP_DATA_FLAG_END) != 0) {
            break;
        }
    }

    outbound_queue_pass_abandoned(queue);
}

/* Moves a chunk to retransmission, or abandons its message when it used all its retransmissions. */
static void outbound_queue_schedule_retransmission(nethernet_sctp_outbound_queue *queue,
                                                   nethernet_sctp_outbound_chunk *chunk)
{
    if (chunk->max_retransmissions != NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS &&
        chunk->transmissions > chunk->max_retransmissions) {
        outbound_queue_abandon_message(queue, chunk);

        return;
    }

    if (chunk->state == NETHERNET_SCTP_CHUNK_IN_FLIGHT) {
        queue->flight_bytes -= chunk->size;
    }

    chunk->state = NETHERNET_SCTP_CHUNK_RETRANSMIT;
    ++queue->retransmit_count;
}

static void outbound_queue_count_acknowledged(const nethernet_sctp_outbound_chunk *chunk, const uint64_t now_ms,
                                              nethernet_sctp_ack_result *out)
{
    if (chunk->state != NETHERNET_SCTP_CHUNK_IN_FLIGHT && chunk->state != NETHERNET_SCTP_CHUNK_RETRANSMIT) {
        return;
    }

    out->acked_bytes += chunk->size;

    if (chunk->transmissions == 1 && chunk->state == NETHERNET_SCTP_CHUNK_IN_FLIGHT) {
        out->rtt_ms = now_ms - chunk->sent_ms;
    }
}

/* Marks a chunk reported in a gap block; returns false when it was already acknowledged or abandoned. */
static bool outbound_queue_gap_acknowledge(nethernet_sctp_outbound_queue *queue, nethernet_sctp_outbound_chunk *chunk,
                                           const uint64_t now_ms, nethernet_sctp_ack_result *out)
{
    if (chunk->state == NETHERNET_SCTP_CHUNK_GAP_ACKED || chunk->state == NETHERNET_SCTP_CHUNK_ABANDONED) {
        return false;
    }

    outbound_queue_count_acknowledged(chunk, now_ms, out);

    if (chunk->state == NETHERNET_SCTP_CHUNK_IN_FLIGHT) {
        queue->flight_bytes -= chunk->size;
    } else {
        --queue->retransmit_count;
    }

    chunk->state = NETHERNET_SCTP_CHUNK_GAP_ACKED;

    return true;
}

static uint32_t outbound_queue_apply_gaps(nethernet_sctp_outbound_queue *queue, const nethernet_sctp_sack_chunk *sack,
                                          const uint64_t now_ms, nethernet_sctp_ack_result *out)
{
    uint32_t highest_newly_acked = sack->cumulative_tsn;
    nethernet_sctp_outbound_chunk *chunk = queue->head;

    for (size_t index = 0; index < sack->gap_count; ++index) {
        const uint32_t start = sack->cumulative_tsn + sack->gaps[index].start;
        const uint32_t end = sack->cumulative_tsn + sack->gaps[index].end;

        while (chunk != NULL && chunk != queue->next_pending && nethernet_sctp_tsn_not_after(chunk->tsn, end)) {
            if (!nethernet_sctp_tsn_before(chunk->tsn, start) &&
                outbound_queue_gap_acknowledge(queue, chunk, now_ms, out)) {
                highest_newly_acked = chunk->tsn;
            }

            chunk = chunk->next;
        }
    }

    return highest_newly_acked;
}

bool nethernet_sctp_outbound_queue_acknowledge(nethernet_sctp_outbound_queue *queue,
                                               const nethernet_sctp_sack_chunk *sack, const uint64_t now_ms,
                                               nethernet_sctp_ack_result *out)
{
    *out = (nethernet_sctp_ack_result){.rtt_ms = UINT64_MAX};

    if (nethernet_sctp_tsn_before(sack->cumulative_tsn, queue->cumulative_ack) ||
        nethernet_sctp_tsn_before(nethernet_sctp_outbound_queue_highest_sent(queue), sack->cumulative_tsn)) {
        return false;
    }

    while (queue->head != NULL && queue->head != queue->next_pending &&
           nethernet_sctp_tsn_not_after(queue->head->tsn, sack->cumulative_tsn)) {
        outbound_queue_count_acknowledged(queue->head, now_ms, out);
        outbound_queue_remove_head(queue);
    }

    out->cumulative_advanced = sack->cumulative_tsn != queue->cumulative_ack;
    queue->cumulative_ack = sack->cumulative_tsn;

    if (nethernet_sctp_tsn_before(queue->advanced_ack, queue->cumulative_ack)) {
        queue->advanced_ack = queue->cumulative_ack;
    }

    const uint32_t highest_newly_acked = outbound_queue_apply_gaps(queue, sack, now_ms, out);

    if (highest_newly_acked == sack->cumulative_tsn) {
        return true;
    }

    for (nethernet_sctp_outbound_chunk *chunk = queue->head;
         chunk != NULL && chunk != queue->next_pending && nethernet_sctp_tsn_before(chunk->tsn, highest_newly_acked);
         chunk = chunk->next) {
        if (chunk->state != NETHERNET_SCTP_CHUNK_IN_FLIGHT || chunk->fast_retransmitted) {
            continue;
        }

        if (++chunk->misses >= fast_retransmit_threshold) {
            chunk->fast_retransmitted = true;
            out->fast_retransmit = true;
            outbound_queue_schedule_retransmission(queue, chunk);
        }
    }

    return true;
}

void nethernet_sctp_outbound_queue_retransmit_all(nethernet_sctp_outbound_queue *queue)
{
    nethernet_sctp_outbound_chunk *lowest = NULL;
    bool any = false;

    for (nethernet_sctp_outbound_chunk *chunk = queue->head; chunk != NULL && chunk != queue->next_pending;
         chunk = chunk->next) {
        if (chunk->state == NETHERNET_SCTP_CHUNK_IN_FLIGHT) {
            outbound_queue_schedule_retransmission(queue, chunk);
            any = true;
        } else if (chunk->state == NETHERNET_SCTP_CHUNK_RETRANSMIT) {
            any = true;
        } else if (chunk->state == NETHERNET_SCTP_CHUNK_GAP_ACKED && lowest == NULL) {
            lowest = chunk;
        }
    }

    if (!any && lowest != NULL) {
        lowest->state = NETHERNET_SCTP_CHUNK_IN_FLIGHT;
        queue->flight_bytes += lowest->size;
        outbound_queue_schedule_retransmission(queue, lowest);
    }
}

void nethernet_sctp_outbound_queue_expire(nethernet_sctp_outbound_queue *queue, const uint64_t now_ms)
{
    /* Runs with every packet sent or received, and most associations never set a lifetime. */
    if (queue->expiring_count == 0) {
        return;
    }

    for (nethernet_sctp_outbound_chunk *chunk = queue->head; chunk != NULL; chunk = chunk->next) {
        if (chunk->expires_ms <= now_ms && chunk->state != NETHERNET_SCTP_CHUNK_ABANDONED &&
            chunk->state != NETHERNET_SCTP_CHUNK_GAP_ACKED) {
            outbound_queue_abandon_message(queue, chunk);
        }
    }
}

bool nethernet_sctp_outbound_queue_forward_tsn(nethernet_sctp_outbound_queue *queue,
                                               nethernet_sctp_forward_tsn_chunk *out)
{
    for (const nethernet_sctp_outbound_chunk *chunk = queue->head; chunk != NULL; chunk = chunk->next) {
        if (chunk->tsn == queue->advanced_ack + 1 && chunk->state == NETHERNET_SCTP_CHUNK_ABANDONED) {
            queue->advanced_ack = chunk->tsn;
        } else if (nethernet_sctp_tsn_before(queue->advanced_ack, chunk->tsn)) {
            break;
        }
    }

    if (queue->advanced_ack == queue->cumulative_ack) {
        return false;
    }

    out->new_cumulative_tsn = queue->advanced_ack;
    out->stream_count = 0;

    for (const nethernet_sctp_outbound_chunk *chunk = queue->head;
         chunk != NULL && nethernet_sctp_tsn_not_after(chunk->tsn, queue->advanced_ack); chunk = chunk->next) {
        if ((chunk->flags & NETHERNET_SCTP_DATA_FLAG_UNORDERED) != 0 ||
            chunk->state != NETHERNET_SCTP_CHUNK_ABANDONED) {
            continue;
        }

        size_t index = 0;

        while (index < out->stream_count && out->streams[index].stream != chunk->stream) {
            ++index;
        }

        if (index == out->stream_count) {
            if (out->stream_count == NETHERNET_SCTP_FORWARD_TSN_STREAM_LIMIT) {
                continue;
            }

            out->streams[out->stream_count++] = (nethernet_sctp_skipped_stream){.stream = chunk->stream,
                                                                                .ssn = chunk->ssn};
        } else if (nethernet_sctp_ssn_before(out->streams[index].ssn, chunk->ssn)) {
            out->streams[index].ssn = chunk->ssn;
        }
    }

    return true;
}

bool nethernet_sctp_outbound_queue_has_outstanding(const nethernet_sctp_outbound_queue *queue)
{
    return queue->head != NULL && queue->head != queue->next_pending;
}

uint32_t nethernet_sctp_outbound_queue_last_tsn(const nethernet_sctp_outbound_queue *queue)
{
    return queue->next_tsn - 1;
}

uint32_t nethernet_sctp_outbound_queue_highest_sent(const nethernet_sctp_outbound_queue *queue)
{
    if (queue->next_pending != NULL) {
        return queue->next_pending->tsn - 1;
    }

    return queue->tail != NULL ? queue->tail->tsn : queue->cumulative_ack;
}
