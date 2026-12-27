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
 * @file lan_packet.h
 * @brief Plain payload of LAN datagrams: discovery request, discovery response and addressed message.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_LAN_LAN_PACKET_H
#define NETHERNET_SIGNALING_LAN_LAN_PACKET_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

#define NETHERNET_LAN_PACKET_HEADER_SIZE   20u   /**< Length, identifier, sender and padding. */
#define NETHERNET_LAN_MESSAGE_DECLARED_MAX 1140u /**< Largest message length the length field reports. */

/** @brief Packet identifier. */
typedef enum nethernet_lan_packet_kind {
    NETHERNET_LAN_PACKET_REQUEST = 0,  /**< Discovery request, broadcast by players looking for games. */
    NETHERNET_LAN_PACKET_RESPONSE = 1, /**< Discovery response carrying the server data. */
    NETHERNET_LAN_PACKET_MESSAGE = 2,  /**< Negotiation signal for one network ID. */
} nethernet_lan_packet_kind;

/** @brief Decoded packet; @c data points into the read buffer or the scratch area. */
typedef struct nethernet_lan_packet {
    nethernet_lan_packet_kind kind; /**< Identifier. */
    uint64_t sender_id;             /**< Network ID of the sender. */
    uint64_t recipient_id;          /**< Network ID of the receiver, for messages. */
    const uint8_t *data;            /**< Server data of a response, or signal text of a message. */
    size_t data_size;               /**< Data size. */
} nethernet_lan_packet;

/**
 * @brief Writes the plain payload of a packet; response data is written as hexadecimal text.
 *
 * @param packet   Packet.
 * @param out      Destination; may be null to measure.
 * @param capacity Destination size.
 * @param out_size Receives the size needed, also when the destination is too small.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_lan_packet_write(const nethernet_lan_packet *packet, uint8_t *out, size_t capacity,
                                            size_t *out_size);

/**
 * @brief Reads a plain payload.
 *
 * @param payload          Payload.
 * @param size             Payload size.
 * @param scratch          Receives the decoded server data of a response.
 * @param scratch_capacity Scratch size; half the payload size always fits.
 * @param out              Receives the packet.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_lan_packet_read(const uint8_t *payload, size_t size, uint8_t *scratch,
                                           size_t scratch_capacity, nethernet_lan_packet *out);

#endif /* NETHERNET_SIGNALING_LAN_LAN_PACKET_H */
