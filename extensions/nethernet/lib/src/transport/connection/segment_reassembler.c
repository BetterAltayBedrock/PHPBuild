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
 * @file segment_reassembler.c
 * @brief Joins the segments of NetherNet messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/connection/segment_reassembler.h"

#include <string.h>

#include "core/memory/allocation.h"
#include "transport/connection/segment_count.h"

/* Segments whose room is reserved ahead when a message starts; the peer only announced the rest. */
enum { reserved_segments = 4 };

void nethernet_segment_reassembler_init(nethernet_segment_reassembler *reassembler,
                                        const nethernet_allocator *allocator, const size_t message_limit)
{
    *reassembler = (nethernet_segment_reassembler){.allocator = allocator, .message_limit = message_limit};
}

void nethernet_segment_reassembler_release(nethernet_segment_reassembler *reassembler)
{
    if (reassembler->buffer != NULL) {
        nethernet_release(reassembler->allocator, reassembler->buffer, reassembler->capacity);
    }

    nethernet_segment_reassembler_init(reassembler, reassembler->allocator, reassembler->message_limit);
}

static nethernet_status reassembler_reserve(nethernet_segment_reassembler *reassembler, const size_t needed)
{
    if (needed <= reassembler->capacity) {
        return NETHERNET_STATUS_OK;
    }

    size_t capacity = reassembler->capacity * 2 > needed ? reassembler->capacity * 2 : needed;
    capacity = capacity > reassembler->message_limit ? reassembler->message_limit : capacity;
    uint8_t *grown = nethernet_allocate(reassembler->allocator, capacity, 1);

    if (grown == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    if (reassembler->buffer != NULL) {
        memcpy(grown, reassembler->buffer, reassembler->size);
        nethernet_release(reassembler->allocator, reassembler->buffer, reassembler->capacity);
    }

    reassembler->buffer = grown;
    reassembler->capacity = capacity;

    return NETHERNET_STATUS_OK;
}

static nethernet_status reassembler_fail(nethernet_segment_reassembler *reassembler, const nethernet_status status)
{
    reassembler->size = 0;
    reassembler->joining = false;

    return status;
}

nethernet_status nethernet_segment_reassembler_accept(nethernet_segment_reassembler *reassembler,
                                                      const uint8_t *segment, const size_t size,
                                                      nethernet_segment_result *out)
{
    *out = (nethernet_segment_result){.complete = false};

    if (segment == NULL || size < NETHERNET_SEGMENT_HEADER_SIZE) {
        return reassembler_fail(reassembler, NETHERNET_STATUS_MALFORMED);
    }

    const uint8_t header = segment[0];
    const uint8_t *payload = segment + NETHERNET_SEGMENT_HEADER_SIZE;
    const size_t payload_size = size - NETHERNET_SEGMENT_HEADER_SIZE;

    if (!reassembler->joining && header == 0) {
        if (payload_size > reassembler->message_limit) {
            return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
        }

        *out = (nethernet_segment_result){.complete = true, .message = payload, .message_size = payload_size};

        return NETHERNET_STATUS_OK;
    }

    if (reassembler->joining && header != reassembler->next_header) {
        return reassembler_fail(reassembler, NETHERNET_STATUS_MALFORMED);
    }

    if (payload_size > reassembler->message_limit - reassembler->size) {
        return reassembler_fail(reassembler, NETHERNET_STATUS_MESSAGE_TOO_LARGE);
    }

    /* Segments are equally sized except the last, so the first one tells the size of a short message. */
    const size_t segments = header < reserved_segments ? (size_t)header + 1 : reserved_segments;
    const size_t expected = reassembler->joining ? reassembler->size + payload_size : segments * payload_size;
    const nethernet_status status =
        reassembler_reserve(reassembler, expected > reassembler->message_limit ? reassembler->message_limit : expected);

    if (status != NETHERNET_STATUS_OK) {
        return reassembler_fail(reassembler, status);
    }

    if (payload_size > 0) {
        memcpy(reassembler->buffer + reassembler->size, payload, payload_size);
    }

    reassembler->size += payload_size;
    reassembler->joining = header != 0;
    reassembler->next_header = (uint8_t)(header - 1u);

    if (header == 0) {
        *out = (nethernet_segment_result){.complete = true,
                                          .message = reassembler->size > 0 ? reassembler->buffer : payload,
                                          .message_size = reassembler->size};
        reassembler->size = 0;
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_segment_reassembler_trim(nethernet_segment_reassembler *reassembler)
{
    if (!reassembler->joining && reassembler->capacity > NETHERNET_SEGMENT_REASSEMBLER_KEEP_LIMIT) {
        nethernet_segment_reassembler_release(reassembler);
    }
}
