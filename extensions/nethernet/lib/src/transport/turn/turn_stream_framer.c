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
 * @file turn_stream_framer.c
 * @brief Splits the byte stream of a TURN connection over TCP or TLS into STUN and ChannelData messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/turn/turn_stream_framer.h"

#include <stdbool.h>
#include <string.h>

#define TURN_STREAM_PREFIX_SIZE 4u
#define TURN_STREAM_STUN_HEADER 20u

/* Size of the message that starts with @p prefix: what the stream carries and what is delivered. */
static bool stream_framer_measure(const uint8_t prefix[TURN_STREAM_PREFIX_SIZE], size_t *out_wire, size_t *out_message)
{
    const size_t length = ((size_t)prefix[2] << 8) | prefix[3];
    const unsigned kind = prefix[0] >> 6;

    if (kind == 0) {
        *out_message = TURN_STREAM_STUN_HEADER + length;
        *out_wire = *out_message;

        return length % 4u == 0;
    }

    if (kind == 1) {
        *out_message = TURN_STREAM_PREFIX_SIZE + length;
        *out_wire = *out_message + nethernet_turn_stream_padding(*out_message);

        return true;
    }

    return false;
}

void nethernet_turn_stream_framer_init(nethernet_turn_stream_framer *framer)
{
    framer->partial_size = 0;
    framer->skip = 0;
}

size_t nethernet_turn_stream_padding(const size_t size)
{
    return (4u - (size % 4u)) % 4u;
}

/* Moves bytes into the partial message until it holds @p target bytes; returns the bytes taken. */
static size_t stream_framer_fill(nethernet_turn_stream_framer *framer, const uint8_t *data, const size_t size,
                                 const size_t target)
{
    const size_t missing = target - framer->partial_size;
    const size_t taken = missing < size ? missing : size;
    memcpy(framer->partial + framer->partial_size, data, taken);
    framer->partial_size += taken;

    return taken;
}

/* Continues the partial message; returns the bytes consumed, or SIZE_MAX for a malformed stream. */
static size_t stream_framer_continue(nethernet_turn_stream_framer *framer, const uint8_t *data, const size_t size,
                                     const nethernet_turn_stream_message handler, void *context)
{
    size_t consumed = 0;

    if (framer->partial_size < TURN_STREAM_PREFIX_SIZE) {
        consumed = stream_framer_fill(framer, data, size, TURN_STREAM_PREFIX_SIZE);

        if (framer->partial_size < TURN_STREAM_PREFIX_SIZE) {
            return consumed;
        }
    }

    size_t wire = 0;
    size_t message = 0;

    if (!stream_framer_measure(framer->partial, &wire, &message)) {
        return SIZE_MAX;
    }

    if (wire > NETHERNET_TURN_STREAM_MESSAGE_LIMIT) {
        framer->skip = wire - framer->partial_size;
        framer->partial_size = 0;

        return consumed;
    }

    consumed += stream_framer_fill(framer, data + consumed, size - consumed, wire);

    if (framer->partial_size == wire) {
        framer->partial_size = 0;
        handler(context, framer->partial, message);
    }

    return consumed;
}

nethernet_status nethernet_turn_stream_framer_feed(nethernet_turn_stream_framer *framer, const uint8_t *data,
                                                   const size_t size, const nethernet_turn_stream_message handler,
                                                   void *context)
{
    size_t offset = 0;

    while (offset < size) {
        const size_t available = size - offset;
        size_t wire = 0;
        size_t message = 0;

        if (framer->skip > 0) {
            const size_t skipped = framer->skip < available ? framer->skip : available;
            framer->skip -= skipped;
            offset += skipped;
        } else if (framer->partial_size == 0 && available >= TURN_STREAM_PREFIX_SIZE &&
                   stream_framer_measure(data + offset, &wire, &message) && wire <= available) {
            /* A whole message in the received bytes is delivered without copying. */
            if (wire <= NETHERNET_TURN_STREAM_MESSAGE_LIMIT) {
                handler(context, data + offset, message);
            }

            offset += wire;
        } else {
            const size_t consumed = stream_framer_continue(framer, data + offset, available, handler, context);

            if (consumed == SIZE_MAX) {
                return NETHERNET_STATUS_MALFORMED;
            }

            offset += consumed;
        }
    }

    return NETHERNET_STATUS_OK;
}
