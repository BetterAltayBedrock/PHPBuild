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
 * @file segment_count.h
 * @brief Segments of a NetherNet message on a data channel: their limits and how many a message needs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_CONNECTION_SEGMENT_COUNT_H
#define NETHERNET_TRANSPORT_CONNECTION_SEGMENT_COUNT_H

#include <stddef.h>
#include <stdint.h>

#define NETHERNET_SEGMENT_HEADER_SIZE  1u     /**< Countdown byte before each segment. */
#define NETHERNET_SEGMENT_COUNT_LIMIT  256u   /**< The countdown byte allows 256 segments. */
#define NETHERNET_SEGMENT_PAYLOAD_SIZE 10000u /**< Payload bytes per segment when sending. */

/** @brief Largest message that can be sent: NETHERNET_SEGMENT_COUNT_LIMIT full segments. */
#define NETHERNET_SEGMENT_MESSAGE_LIMIT ((size_t)NETHERNET_SEGMENT_COUNT_LIMIT * NETHERNET_SEGMENT_PAYLOAD_SIZE)

/**
 * @brief Returns the segments a message needs; an empty message needs one.
 *
 * @param message_size Message size.
 * @param payload_size Payload bytes per segment.
 * @return Segment count, or zero when the message needs more than NETHERNET_SEGMENT_COUNT_LIMIT segments or
 *         @p payload_size is zero.
 */
uint32_t nethernet_segment_count(size_t message_size, size_t payload_size);

#endif /* NETHERNET_TRANSPORT_CONNECTION_SEGMENT_COUNT_H */
