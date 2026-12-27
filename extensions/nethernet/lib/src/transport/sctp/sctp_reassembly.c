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
 * @file sctp_reassembly.c
 * @brief Rebuilds user messages from received DATA chunks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_reassembly.h"

#include "core/memory/allocation.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_serial.h"

struct nethernet_sctp_fragment {
    nethernet_sctp_fragment *previous;
    nethernet_sctp_fragment *next;
    uint32_t tsn;
    uint32_t ppid;
    uint16_t stream;
    uint16_t ssn;
    uint8_t flags;
    size_t size;
    uint8_t data[];
};

void nethernet_sctp_reassembly_init(nethernet_sctp_reassembly *reassembly, const nethernet_allocator *allocator,
                                    const nethernet_sctp_deliver_function deliver, void *context)
{
    *reassembly = (nethernet_sctp_reassembly){.allocator = allocator, .deliver = deliver, .context = context};
    nethernet_sctp_stream_table_init(&reassembly->expected, allocator);
}

size_t nethernet_sctp_reassembly_cost(const size_t size)
{
    return sizeof(nethernet_sctp_fragment) + size;
}

static bool reassembly_begins_ordered(const nethernet_sctp_fragment *fragment)
{
    return (fragment->flags & (NETHERNET_SCTP_DATA_FLAG_BEGIN | NETHERNET_SCTP_DATA_FLAG_UNORDERED)) ==
           NETHERNET_SCTP_DATA_FLAG_BEGIN;
}

static void reassembly_unlink(nethernet_sctp_reassembly *reassembly, nethernet_sctp_fragment *fragment)
{
    if (fragment->previous != NULL) {
        fragment->previous->next = fragment->next;
    } else {
        reassembly->head = fragment->next;
    }

    if (fragment->next != NULL) {
        fragment->next->previous = fragment->previous;
    } else {
        reassembly->tail = fragment->previous;
    }

    const size_t cost = nethernet_sctp_reassembly_cost(fragment->size);
    reassembly->buffered_bytes -= cost;
    --reassembly->fragment_count;
    reassembly->ordered_begin_count -= reassembly_begins_ordered(fragment) ? 1 : 0;
    nethernet_release(reassembly->allocator, fragment, cost);
}

void nethernet_sctp_reassembly_release(nethernet_sctp_reassembly *reassembly)
{
    while (reassembly->head != NULL) {
        reassembly_unlink(reassembly, reassembly->head);
    }

    nethernet_sctp_stream_table_release(&reassembly->expected);
}

static bool reassembly_follows(const nethernet_sctp_fragment *earlier, const nethernet_sctp_fragment *later)
{
    const bool unordered = (earlier->flags & NETHERNET_SCTP_DATA_FLAG_UNORDERED) != 0;

    /* Receivers ignore the sequence number of unordered messages. */
    return later->tsn == earlier->tsn + 1 && later->stream == earlier->stream &&
           ((later->flags & NETHERNET_SCTP_DATA_FLAG_UNORDERED) != 0) == unordered &&
           (unordered || later->ssn == earlier->ssn);
}

/* Returns the last fragment of the message of @p fragment when every fragment from there on is held, or null. */
static nethernet_sctp_fragment *reassembly_message_end(nethernet_sctp_fragment *fragment)
{
    nethernet_sctp_fragment *last = fragment;

    while ((last->flags & NETHERNET_SCTP_DATA_FLAG_END) == 0) {
        if (last->next == NULL || !reassembly_follows(last, last->next) ||
            (last->next->flags & NETHERNET_SCTP_DATA_FLAG_BEGIN) != 0) {
            return NULL;
        }

        last = last->next;
    }

    return last;
}

/* Returns the first fragment of the message of @p fragment when every fragment up to there is held, or null. */
static nethernet_sctp_fragment *reassembly_message_start(nethernet_sctp_fragment *fragment)
{
    nethernet_sctp_fragment *first = fragment;

    while ((first->flags & NETHERNET_SCTP_DATA_FLAG_BEGIN) == 0) {
        if (first->previous == NULL || !reassembly_follows(first->previous, first) ||
            (first->previous->flags & NETHERNET_SCTP_DATA_FLAG_END) != 0) {
            return NULL;
        }

        first = first->previous;
    }

    return first;
}

static nethernet_status reassembly_deliver_range(nethernet_sctp_reassembly *reassembly, nethernet_sctp_fragment *first,
                                                 nethernet_sctp_fragment *last)
{
    const uint16_t stream = first->stream;
    const uint32_t ppid = first->ppid;
    size_t size = 0;

    for (const nethernet_sctp_fragment *fragment = first;; fragment = fragment->next) {
        size += fragment->size;

        if (fragment == last) {
            break;
        }
    }

    uint8_t *message = nethernet_allocate(reassembly->allocator, size, 1);

    if (message == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    size_t offset = 0;
    nethernet_sctp_fragment *fragment = first;

    while (fragment != NULL) {
        nethernet_sctp_fragment *next = fragment == last ? NULL : fragment->next;
        memcpy(message + offset, fragment->data, fragment->size);
        offset += fragment->size;
        reassembly_unlink(reassembly, fragment);
        fragment = next;
    }

    reassembly->deliver(reassembly->context, stream, ppid, message, size);
    nethernet_release(reassembly->allocator, message, size);

    return NETHERNET_STATUS_OK;
}

/* Returns the first fragment of an ordered message, looking from @p from on, or null. */
static nethernet_sctp_fragment *reassembly_find_message(nethernet_sctp_fragment *from, const uint16_t stream,
                                                        const uint16_t ssn)
{
    for (nethernet_sctp_fragment *fragment = from; fragment != NULL; fragment = fragment->next) {
        if (fragment->stream == stream && fragment->ssn == ssn && reassembly_begins_ordered(fragment)) {
            return fragment;
        }
    }

    return NULL;
}

/* Delivers a complete ordered message, the next one its stream expects. */
static nethernet_status reassembly_deliver_ordered(nethernet_sctp_reassembly *reassembly,
                                                   nethernet_sctp_fragment *first, nethernet_sctp_fragment *last)
{
    const nethernet_status status = nethernet_sctp_stream_table_set(&reassembly->expected, first->stream,
                                                                    (uint16_t)(first->ssn + 1));

    return status == NETHERNET_STATUS_OK ? reassembly_deliver_range(reassembly, first, last) : status;
}

/**
 * Delivers held ordered messages of a stream while the next expected one is complete.
 *
 * The messages of a stream have ascending TSNs, so each one is looked for behind the one before, starting at @p from. A
 * hostile peer can make this walk all the held fragments, whose number is limited.
 */
static nethernet_status reassembly_drain_stream(nethernet_sctp_reassembly *reassembly, const uint16_t stream,
                                                nethernet_sctp_fragment *from)
{
    while (reassembly->ordered_begin_count > 0) {
        const uint16_t expected = nethernet_sctp_stream_table_get(&reassembly->expected, stream);
        nethernet_sctp_fragment *first = reassembly_find_message(from, stream, expected);
        nethernet_sctp_fragment *last = first != NULL ? reassembly_message_end(first) : NULL;

        if (last == NULL) {
            return NETHERNET_STATUS_OK;
        }

        from = last->next;
        const nethernet_status status = reassembly_deliver_ordered(reassembly, first, last);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }
    }

    return NETHERNET_STATUS_OK;
}

/* Delivers what became deliverable in any stream, in one walk: a FORWARD TSN can name hundreds of streams. */
static nethernet_status reassembly_drain_streams(nethernet_sctp_reassembly *reassembly)
{
    nethernet_sctp_fragment *fragment = reassembly->head;

    while (fragment != NULL && reassembly->ordered_begin_count > 0) {
        const bool expected = reassembly_begins_ordered(fragment) &&
                              fragment->ssn ==
                                  nethernet_sctp_stream_table_get(&reassembly->expected, fragment->stream);
        nethernet_sctp_fragment *last = expected ? reassembly_message_end(fragment) : NULL;
        nethernet_sctp_fragment *next = last != NULL ? last->next : fragment->next;
        const nethernet_status status = last != NULL ? reassembly_deliver_ordered(reassembly, fragment, last)
                                                     : NETHERNET_STATUS_OK;

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }

        fragment = next;
    }

    return NETHERNET_STATUS_OK;
}

static nethernet_status reassembly_hold(nethernet_sctp_reassembly *reassembly, const nethernet_sctp_data_chunk *chunk,
                                        nethernet_sctp_fragment **out_fragment)
{
    const size_t cost = nethernet_sctp_reassembly_cost(chunk->size);
    nethernet_sctp_fragment *fragment = nethernet_allocate(reassembly->allocator, cost,
                                                           _Alignof(nethernet_sctp_fragment));

    if (fragment == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    *fragment = (nethernet_sctp_fragment){
        .tsn = chunk->tsn,
        .ppid = chunk->ppid,
        .stream = chunk->stream,
        .ssn = chunk->ssn,
        .flags = chunk->flags,
        .size = chunk->size,
    };
    memcpy(fragment->data, chunk->data, chunk->size);
    nethernet_sctp_fragment *before = reassembly->tail;

    while (before != NULL && nethernet_sctp_tsn_before(chunk->tsn, before->tsn)) {
        before = before->previous;
    }

    fragment->previous = before;
    fragment->next = before != NULL ? before->next : reassembly->head;

    if (fragment->next != NULL) {
        fragment->next->previous = fragment;
    } else {
        reassembly->tail = fragment;
    }

    if (before != NULL) {
        before->next = fragment;
    } else {
        reassembly->head = fragment;
    }

    reassembly->buffered_bytes += cost;
    ++reassembly->fragment_count;
    reassembly->ordered_begin_count += reassembly_begins_ordered(fragment) ? 1 : 0;
    *out_fragment = fragment;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_sctp_reassembly_insert(nethernet_sctp_reassembly *reassembly,
                                                  const nethernet_sctp_data_chunk *chunk)
{
    const bool unordered = (chunk->flags & NETHERNET_SCTP_DATA_FLAG_UNORDERED) != 0;
    const bool whole = (chunk->flags & (NETHERNET_SCTP_DATA_FLAG_BEGIN | NETHERNET_SCTP_DATA_FLAG_END)) ==
                       (NETHERNET_SCTP_DATA_FLAG_BEGIN | NETHERNET_SCTP_DATA_FLAG_END);

    if (whole && unordered) {
        reassembly->deliver(reassembly->context, chunk->stream, chunk->ppid, chunk->data, chunk->size);

        return NETHERNET_STATUS_OK;
    }

    if (whole && chunk->ssn == nethernet_sctp_stream_table_get(&reassembly->expected, chunk->stream)) {
        const nethernet_status status =
            nethernet_sctp_stream_table_set(&reassembly->expected, chunk->stream, (uint16_t)(chunk->ssn + 1));

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }

        reassembly->deliver(reassembly->context, chunk->stream, chunk->ppid, chunk->data, chunk->size);

        return reassembly_drain_stream(reassembly, chunk->stream, reassembly->head);
    }

    nethernet_sctp_fragment *fragment = NULL;
    nethernet_status status = reassembly_hold(reassembly, chunk, &fragment);

    if (status != NETHERNET_STATUS_OK ||
        (!unordered && chunk->ssn != nethernet_sctp_stream_table_get(&reassembly->expected, chunk->stream))) {
        return status;
    }

    /* The end is looked for first: while a message arrives in order there is nothing after its newest fragment, and the
       walk back over the whole message happens once. */
    nethernet_sctp_fragment *last = reassembly_message_end(fragment);
    nethernet_sctp_fragment *first = last != NULL ? reassembly_message_start(fragment) : NULL;

    if (first == NULL) {
        return NETHERNET_STATUS_OK;
    }

    if (unordered) {
        return reassembly_deliver_range(reassembly, first, last);
    }

    nethernet_sctp_fragment *behind = last->next;
    status = reassembly_deliver_ordered(reassembly, first, last);

    return status == NETHERNET_STATUS_OK ? reassembly_drain_stream(reassembly, chunk->stream, behind) : status;
}

static bool reassembly_is_abandoned(const nethernet_sctp_reassembly *reassembly,
                                    const nethernet_sctp_fragment *fragment)
{
    if ((fragment->flags & NETHERNET_SCTP_DATA_FLAG_UNORDERED) != 0) {
        return true;
    }

    return nethernet_sctp_ssn_before(fragment->ssn,
                                     nethernet_sctp_stream_table_get(&reassembly->expected, fragment->stream));
}

nethernet_status nethernet_sctp_reassembly_skip(nethernet_sctp_reassembly *reassembly,
                                                const nethernet_sctp_forward_tsn_chunk *forward)
{
    for (size_t index = 0; index < forward->stream_count; ++index) {
        const nethernet_sctp_skipped_stream *skipped = &forward->streams[index];
        const uint16_t expected = nethernet_sctp_stream_table_get(&reassembly->expected, skipped->stream);

        if (!nethernet_sctp_ssn_before(skipped->ssn, expected)) {
            const nethernet_status status =
                nethernet_sctp_stream_table_set(&reassembly->expected, skipped->stream, (uint16_t)(skipped->ssn + 1));

            if (status != NETHERNET_STATUS_OK) {
                return status;
            }
        }
    }

    nethernet_sctp_fragment *fragment = reassembly->head;

    while (fragment != NULL && nethernet_sctp_tsn_not_after(fragment->tsn, forward->new_cumulative_tsn)) {
        nethernet_sctp_fragment *next = fragment->next;

        if (reassembly_is_abandoned(reassembly, fragment)) {
            reassembly_unlink(reassembly, fragment);
        }

        fragment = next;
    }

    return reassembly_drain_streams(reassembly);
}

void nethernet_sctp_reassembly_reset_stream(nethernet_sctp_reassembly *reassembly, const uint16_t stream)
{
    nethernet_sctp_stream_table_set(&reassembly->expected, stream, 0);
}
