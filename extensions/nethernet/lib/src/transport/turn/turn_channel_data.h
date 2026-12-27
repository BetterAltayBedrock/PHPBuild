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
 * @file turn_channel_data.h
 * @brief ChannelData messages: datagrams to and from a bound peer behind a four-byte header (RFC 8656 section 12.4).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_TURN_TURN_CHANNEL_DATA_H
#define NETHERNET_TRANSPORT_TURN_TURN_CHANNEL_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

/** @brief Size of the ChannelData header. */
#define NETHERNET_TURN_CHANNEL_DATA_HEADER_SIZE 4u

/**
 * @brief Tells ChannelData apart from STUN by its first two bits (01).
 *
 * @param data Datagram.
 * @param size Its size.
 * @return True when the datagram starts like ChannelData.
 */
bool nethernet_turn_channel_data_is(const uint8_t *data, size_t size);

/**
 * @brief Writes a ChannelData message without padding, as allowed over UDP.
 *
 * @param channel  Channel number, NETHERNET_TURN_CHANNEL_FIRST to NETHERNET_TURN_CHANNEL_LAST.
 * @param payload  Datagram; may be null when @p size is zero.
 * @param size     Datagram size; at most 65535.
 * @param out      Destination.
 * @param capacity Destination size.
 * @param out_size Receives the message size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_turn_channel_data_write(uint16_t channel, const void *payload, size_t size, uint8_t *out,
                                                   size_t capacity, size_t *out_size);

/**
 * @brief Reads a ChannelData message; trailing padding is ignored.
 *
 * @param data        Datagram.
 * @param size        Its size.
 * @param out_channel Receives the channel number.
 * @param out_payload Receives the datagram, pointing into @p data.
 * @param out_size    Receives the datagram size.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_turn_channel_data_read(const uint8_t *data, size_t size, uint16_t *out_channel,
                                                  const uint8_t **out_payload, size_t *out_size);

#endif /* NETHERNET_TRANSPORT_TURN_TURN_CHANNEL_DATA_H */
