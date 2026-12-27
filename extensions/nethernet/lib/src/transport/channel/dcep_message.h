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
 * @file dcep_message.h
 * @brief Data Channel Establishment Protocol messages: DATA_CHANNEL_OPEN and DATA_CHANNEL_ACK (RFC 8832).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_CHANNEL_DCEP_MESSAGE_H
#define NETHERNET_TRANSPORT_CHANNEL_DCEP_MESSAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

#define NETHERNET_DCEP_MESSAGE_ACK  0x02u /**< DATA_CHANNEL_ACK. */
#define NETHERNET_DCEP_MESSAGE_OPEN 0x03u /**< DATA_CHANNEL_OPEN. */

#define NETHERNET_DCEP_OPEN_HEADER_SIZE 12u /**< OPEN size without label and protocol. */

/** @brief Payload protocol identifiers of WebRTC data channels (RFC 8831 section 8). */
#define NETHERNET_PPID_DCEP         50u
#define NETHERNET_PPID_STRING       51u
#define NETHERNET_PPID_BINARY       53u
#define NETHERNET_PPID_STRING_EMPTY 56u
#define NETHERNET_PPID_BINARY_EMPTY 57u

/** @brief Bit of the channel type that lifts the ordering; the rest is the type of an ordered channel. */
#define NETHERNET_DCEP_FLAG_UNORDERED 0x80u

/** @brief Channel type of an OPEN message. */
typedef enum nethernet_dcep_channel_type {
    NETHERNET_DCEP_RELIABLE = 0x00,                          /**< Ordered and fully reliable. */
    NETHERNET_DCEP_PARTIAL_RELIABLE_REXMIT = 0x01,           /**< Ordered, limited retransmissions. */
    NETHERNET_DCEP_PARTIAL_RELIABLE_TIMED = 0x02,            /**< Ordered, limited lifetime. */
    NETHERNET_DCEP_RELIABLE_UNORDERED = 0x80,                /**< Unordered and fully reliable. */
    NETHERNET_DCEP_PARTIAL_RELIABLE_REXMIT_UNORDERED = 0x81, /**< Unordered, limited retransmissions. */
    NETHERNET_DCEP_PARTIAL_RELIABLE_TIMED_UNORDERED = 0x82,  /**< Unordered, limited lifetime. */
} nethernet_dcep_channel_type;

/** @brief Decoded OPEN; label and protocol point into the message. */
typedef struct nethernet_dcep_open {
    uint8_t channel_type;    /**< A nethernet_dcep_channel_type value. */
    uint16_t priority;       /**< Priority hint. */
    uint32_t reliability;    /**< Retransmissions or lifetime in milliseconds, by channel type. */
    const uint8_t *label;    /**< Channel label, UTF-8. */
    size_t label_size;       /**< Label size. */
    const uint8_t *protocol; /**< Subprotocol, UTF-8. */
    size_t protocol_size;    /**< Subprotocol size. */
} nethernet_dcep_open;

/**
 * @brief Decodes an OPEN.
 *
 * @param data Message with PPID NETHERNET_PPID_DCEP and type NETHERNET_DCEP_MESSAGE_OPEN.
 * @param size Message size.
 * @param out  Receives the fields.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when the sizes do not match or the type is unknown.
 */
nethernet_status nethernet_dcep_open_parse(const uint8_t *data, size_t size, nethernet_dcep_open *out);

/**
 * @brief Encodes an OPEN.
 *
 * @param open     Fields; label and protocol are copied.
 * @param out      Destination.
 * @param capacity Destination size; NETHERNET_DCEP_OPEN_HEADER_SIZE plus label and protocol sizes are needed.
 * @return Bytes written, or zero when the destination is too small or a size exceeds 65535.
 */
size_t nethernet_dcep_open_write(const nethernet_dcep_open *open, uint8_t *out, size_t capacity);

/** @brief Returns true for the channel types delivered without ordering. */
bool nethernet_dcep_channel_type_unordered(uint8_t channel_type);

/** @brief Returns true for the channel types known by RFC 8832. */
bool nethernet_dcep_channel_type_known(uint8_t channel_type);

#endif /* NETHERNET_TRANSPORT_CHANNEL_DCEP_MESSAGE_H */
