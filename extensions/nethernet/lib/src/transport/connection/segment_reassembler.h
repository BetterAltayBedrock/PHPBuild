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
 * @file segment_reassembler.h
 * @brief Joins the segments of NetherNet messages received on the reliable channel.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_CONNECTION_SEGMENT_REASSEMBLER_H
#define NETHERNET_TRANSPORT_CONNECTION_SEGMENT_REASSEMBLER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Largest buffer kept between messages. */
#define NETHERNET_SEGMENT_REASSEMBLER_KEEP_LIMIT (64u * 1024u)

/** @brief Reassembler state. */
typedef struct nethernet_segment_reassembler {
    const nethernet_allocator *allocator; /**< Provider of the buffer. */
    uint8_t *buffer;                      /**< Joined payload. */
    size_t capacity;                      /**< Buffer size. */
    size_t size;                          /**< Bytes joined so far. */
    size_t message_limit;                 /**< Largest joined message. */
    uint8_t next_header;                  /**< Countdown the next segment must carry. */
    bool joining;                         /**< A message is incomplete. */
} nethernet_segment_reassembler;

/** @brief Outcome of one segment. */
typedef struct nethernet_segment_result {
    bool complete;          /**< A whole message is available. */
    const uint8_t *message; /**< Message; valid until the next call. */
    size_t message_size;    /**< Message size. */
} nethernet_segment_result;

/**
 * @brief Prepares an empty reassembler.
 *
 * @param reassembler   Reassembler.
 * @param allocator     Provider of the buffer; must outlive the reassembler.
 * @param message_limit Largest joined message.
 */
void nethernet_segment_reassembler_init(nethernet_segment_reassembler *reassembler,
                                        const nethernet_allocator *allocator, size_t message_limit);

/** @brief Frees the buffer. */
void nethernet_segment_reassembler_release(nethernet_segment_reassembler *reassembler);

/**
 * @brief Accepts one segment.
 *
 * A message in a single segment is returned as a view into @p segment without copying.
 *
 * @param reassembler Reassembler.
 * @param segment     Segment as received from the channel.
 * @param size        Segment size.
 * @param out         Receives the outcome.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED for an empty segment or a wrong countdown,
 *         NETHERNET_STATUS_MESSAGE_TOO_LARGE or NETHERNET_STATUS_OUT_OF_MEMORY; after an error the partial message
 *         is discarded.
 */
nethernet_status nethernet_segment_reassembler_accept(nethernet_segment_reassembler *reassembler,
                                                      const uint8_t *segment, size_t size,
                                                      nethernet_segment_result *out);

/**
 * @brief Frees the buffer of a delivered message when it is larger than NETHERNET_SEGMENT_REASSEMBLER_KEEP_LIMIT.
 *
 * The message returned last is not valid after the call. Does nothing while a message is incomplete.
 *
 * @param reassembler Reassembler.
 */
void nethernet_segment_reassembler_trim(nethernet_segment_reassembler *reassembler);

#endif /* NETHERNET_TRANSPORT_CONNECTION_SEGMENT_REASSEMBLER_H */
