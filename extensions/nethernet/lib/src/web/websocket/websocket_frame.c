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
 * @file websocket_frame.c
 * @brief WebSocket frames (RFC 6455): writing and an incremental reader that reassembles messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/websocket/websocket_frame.h"

#include <string.h>

#include "core/base/checked_size.h"
#include "core/memory/allocation.h"

#define WEBSOCKET_FRAME_FINAL    0x80u
#define WEBSOCKET_FRAME_RESERVED 0x70u
#define WEBSOCKET_FRAME_MASKED   0x80u
#define WEBSOCKET_FRAME_OPCODE   0x0fu
#define WEBSOCKET_FRAME_LENGTH   0x7fu
#define WEBSOCKET_FRAME_CONTROL  0x08u /* Opcode bit of the control frames. */

/* Largest size the second byte holds, which is also the limit of control frames, and its values that announce a 16-bit
 * or a 64-bit size after it. */
#define WEBSOCKET_LENGTH_SHORT_LIMIT 125u
#define WEBSOCKET_LENGTH_16          126u
#define WEBSOCKET_LENGTH_64          127u

static bool frame_is_control(const uint8_t opcode)
{
    return (opcode & WEBSOCKET_FRAME_CONTROL) != 0;
}

nethernet_status nethernet_websocket_frame_write(const nethernet_websocket_opcode opcode, const void *payload,
                                                 const size_t size, const uint8_t mask[4], uint8_t *out,
                                                 const size_t capacity, size_t *out_size)
{
    if ((payload == NULL && size > 0) || (frame_is_control((uint8_t)opcode) && size > WEBSOCKET_LENGTH_SHORT_LIMIT)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    size_t extended = 0;

    if (size > UINT16_MAX) {
        extended = 8;
    } else if (size > WEBSOCKET_LENGTH_SHORT_LIMIT) {
        extended = 2;
    }

    const size_t header = 2u + extended + (mask != NULL ? 4u : 0u);
    *out_size = header + size;

    if (out == NULL || capacity < *out_size) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    size_t offset = 2;
    out[0] = (uint8_t)(WEBSOCKET_FRAME_FINAL | (unsigned)opcode);
    out[1] = mask != NULL ? WEBSOCKET_FRAME_MASKED : 0;

    if (size > UINT16_MAX) {
        out[1] |= WEBSOCKET_LENGTH_64;

        for (size_t index = 0; index < 8; ++index) {
            out[offset++] = (uint8_t)((uint64_t)size >> (56 - (8 * index)));
        }
    } else if (size > WEBSOCKET_LENGTH_SHORT_LIMIT) {
        out[1] |= WEBSOCKET_LENGTH_16;
        out[offset++] = (uint8_t)(size >> 8);
        out[offset++] = (uint8_t)size;
    } else {
        out[1] |= (uint8_t)size;
    }

    if (mask != NULL) {
        memcpy(out + offset, mask, 4);
        offset += 4;
    }

    if (size > 0) {
        memcpy(out + offset, payload, size);
    }

    for (size_t index = 0; mask != NULL && index < size; ++index) {
        out[offset + index] ^= mask[index % 4];
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_websocket_reader_init(nethernet_websocket_reader *reader, const nethernet_allocator *allocator,
                                     const size_t message_limit, const bool expect_masked,
                                     const nethernet_websocket_reader_events *events, void *context)
{
    memset(reader, 0, sizeof(*reader));
    reader->allocator = allocator;
    reader->events = *events;
    reader->context = context;
    reader->message_limit = message_limit;
    reader->expect_masked = expect_masked;
}

static bool reader_reserve(const nethernet_allocator *allocator, uint8_t **buffer, size_t *capacity,
                           const size_t needed)
{
    if (needed <= *capacity) {
        return true;
    }

    size_t grown = *capacity == 0 ? 1024 : *capacity;

    while (grown < needed) {
        grown *= 2;
    }

    uint8_t *replacement = nethernet_allocate(allocator, grown, 1);

    if (replacement == NULL) {
        return false;
    }

    if (*buffer != NULL) {
        memcpy(replacement, *buffer, *capacity);
        nethernet_release(allocator, *buffer, *capacity);
    }

    *buffer = replacement;
    *capacity = grown;

    return true;
}

/* Header fields of one frame. */
typedef struct reader_header {
    uint8_t opcode;  /* Frame opcode. */
    bool final;      /* Last frame of its message. */
    bool masked;     /* A masking key follows the length. */
    uint64_t length; /* Payload size. */
    size_t size;     /* Header size, including the extended length and the masking key. */
} reader_header;

/* Reads a frame header; @p out->size stays zero while the header is incomplete. */
static nethernet_status reader_read_header(const nethernet_websocket_reader *reader, const uint8_t *data,
                                           const size_t size, reader_header *out)
{
    *out = (reader_header){
        .opcode = data[0] & WEBSOCKET_FRAME_OPCODE,
        .final = (data[0] & WEBSOCKET_FRAME_FINAL) != 0,
        .masked = (data[1] & WEBSOCKET_FRAME_MASKED) != 0,
        .length = data[1] & WEBSOCKET_FRAME_LENGTH,
        .size = 0,
    };
    const bool unknown = (out->opcode > NETHERNET_WEBSOCKET_BINARY && out->opcode < NETHERNET_WEBSOCKET_CLOSE) ||
                         out->opcode > NETHERNET_WEBSOCKET_PONG;
    const bool bad_control =
        frame_is_control(out->opcode) && (!out->final || out->length > WEBSOCKET_LENGTH_SHORT_LIMIT);

    if ((data[0] & WEBSOCKET_FRAME_RESERVED) != 0 || out->masked != reader->expect_masked || unknown || bad_control) {
        return NETHERNET_STATUS_MALFORMED;
    }

    size_t extended = 0;

    if (out->length == WEBSOCKET_LENGTH_16) {
        extended = 2;
    } else if (out->length == WEBSOCKET_LENGTH_64) {
        extended = 8;
    }

    const size_t header = 2 + extended + (out->masked ? 4u : 0u);

    if (size < header) {
        return NETHERNET_STATUS_OK;
    }

    if (extended > 0) {
        out->length = 0;

        for (size_t index = 0; index < extended; ++index) {
            out->length = out->length << 8 | data[2 + index];
        }
    }

    out->size = header;

    return out->length > reader->message_limit ? NETHERNET_STATUS_MESSAGE_TOO_LARGE : NETHERNET_STATUS_OK;
}

/* Delivers a data frame, joining the fragments of a message. */
static nethernet_status reader_deliver(nethernet_websocket_reader *reader, const reader_header *header,
                                       const uint8_t *payload)
{
    const size_t length = nethernet_size_from_u64(header->length);
    const bool continuation = header->opcode == NETHERNET_WEBSOCKET_CONTINUATION;

    if (continuation != reader->in_message) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (header->final && !reader->in_message) {
        reader->events.on_message(reader->context, (nethernet_websocket_opcode)header->opcode, payload, length);

        return NETHERNET_STATUS_OK;
    }

    if (reader->message_size + length > reader->message_limit) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    if (length > 0 && !reader_reserve(reader->allocator, &reader->message, &reader->message_capacity,
                                      reader->message_size + length)) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    if (!reader->in_message) {
        reader->message_opcode = (nethernet_websocket_opcode)header->opcode;
        reader->in_message = true;
    }

    if (length > 0) {
        memcpy(reader->message + reader->message_size, payload, length);
        reader->message_size += length;
    }

    if (header->final) {
        reader->in_message = false;
        const size_t assembled = reader->message_size;
        reader->message_size = 0;
        reader->events.on_message(reader->context, reader->message_opcode,
                                  reader->message != NULL ? reader->message : payload, assembled);
    }

    return NETHERNET_STATUS_OK;
}

/* Returns the size of one complete frame at the start of @p data, zero while incomplete. */
static nethernet_status reader_frame(nethernet_websocket_reader *reader, uint8_t *data, const size_t size,
                                     size_t *out_consumed)
{
    *out_consumed = 0;

    if (size < 2) {
        return NETHERNET_STATUS_OK;
    }

    reader_header header;
    const nethernet_status status = reader_read_header(reader, data, size, &header);

    if (status != NETHERNET_STATUS_OK || header.size == 0 || size - header.size < header.length) {
        return status;
    }

    const size_t length = nethernet_size_from_u64(header.length);
    uint8_t *payload = data + header.size;

    if (header.masked) {
        const uint8_t *mask = payload - 4;

        for (size_t index = 0; index < length; ++index) {
            payload[index] ^= mask[index % 4];
        }
    }

    *out_consumed = header.size + length;

    if (frame_is_control(header.opcode)) {
        reader->events.on_control(reader->context, (nethernet_websocket_opcode)header.opcode, payload, length);

        return NETHERNET_STATUS_OK;
    }

    return reader_deliver(reader, &header, payload);
}

nethernet_status nethernet_websocket_reader_feed(nethernet_websocket_reader *reader, const uint8_t *data,
                                                 const size_t size)
{
    reader->stopped = false;

    if (!reader_reserve(reader->allocator, &reader->pending, &reader->pending_capacity, reader->pending_size + size)) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    memcpy(reader->pending + reader->pending_size, data, size);
    reader->pending_size += size;
    size_t offset = 0;

    while (!reader->stopped) {
        size_t consumed = 0;
        const nethernet_status status =
            reader_frame(reader, reader->pending + offset, reader->pending_size - offset, &consumed);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }

        if (consumed == 0) {
            break;
        }

        offset += consumed;
    }

    if (reader->stopped) {
        return NETHERNET_STATUS_OK;
    }

    memmove(reader->pending, reader->pending + offset, reader->pending_size - offset);
    reader->pending_size -= offset;

    return NETHERNET_STATUS_OK;
}

void nethernet_websocket_reader_stop(nethernet_websocket_reader *reader)
{
    reader->stopped = true;
}

void nethernet_websocket_reader_release(nethernet_websocket_reader *reader)
{
    if (reader->pending != NULL) {
        nethernet_release(reader->allocator, reader->pending, reader->pending_capacity);
    }

    if (reader->message != NULL) {
        nethernet_release(reader->allocator, reader->message, reader->message_capacity);
    }

    reader->pending = NULL;
    reader->message = NULL;
    reader->pending_capacity = 0;
    reader->message_capacity = 0;
}
