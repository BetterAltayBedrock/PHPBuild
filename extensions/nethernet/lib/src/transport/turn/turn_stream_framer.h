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
 * @file turn_stream_framer.h
 * @brief Splits the byte stream of a TURN connection over TCP or TLS into STUN and ChannelData messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_TURN_TURN_STREAM_FRAMER_H
#define NETHERNET_TRANSPORT_TURN_TURN_STREAM_FRAMER_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

/** @brief Largest message delivered; longer ones are skipped, as a datagram socket would truncate them. */
#define NETHERNET_TURN_STREAM_MESSAGE_LIMIT 4096u

/**
 * @brief Receives one complete message.
 *
 * @param context Value given to nethernet_turn_stream_framer_feed().
 * @param data    STUN message, or ChannelData message without its padding; valid during the call.
 * @param size    Message size.
 */
typedef void (*nethernet_turn_stream_message)(void *context, const uint8_t *data, size_t size);

/** @brief Framer of one connection; it holds at most one partial message. */
typedef struct nethernet_turn_stream_framer {
    uint8_t partial[NETHERNET_TURN_STREAM_MESSAGE_LIMIT]; /**< Start of the message being received. */
    size_t partial_size;                                  /**< Bytes held in @ref partial. */
    size_t skip;                                          /**< Bytes of an oversized message still to discard. */
} nethernet_turn_stream_framer;

/**
 * @brief Prepares an empty framer.
 *
 * @param framer Framer.
 */
void nethernet_turn_stream_framer_init(nethernet_turn_stream_framer *framer);

/**
 * @brief Consumes received bytes and delivers every message they complete (RFC 8656, section 12.5: over a stream
 * a STUN message is delimited by its length field and ChannelData is padded to a multiple of four bytes).
 *
 * @param framer  Framer.
 * @param data    Received bytes.
 * @param size    Number of bytes.
 * @param handler Receiver of the messages.
 * @param context Argument of @p handler.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when the stream holds neither kind of message; the
 *         connection cannot be resynchronized after that.
 */
nethernet_status nethernet_turn_stream_framer_feed(nethernet_turn_stream_framer *framer, const uint8_t *data,
                                                   size_t size, nethernet_turn_stream_message handler, void *context);

/**
 * @brief Pads a ChannelData message for a stream.
 *
 * @param size Size of the message with its header.
 * @return Zero bytes to append, between 0 and 3.
 */
size_t nethernet_turn_stream_padding(size_t size);

#endif /* NETHERNET_TRANSPORT_TURN_TURN_STREAM_FRAMER_H */
