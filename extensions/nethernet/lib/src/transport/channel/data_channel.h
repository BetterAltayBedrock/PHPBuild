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
 * @file data_channel.h
 * @brief One WebRTC data channel: its stream, reliability, state and label.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_CHANNEL_DATA_CHANNEL_H
#define NETHERNET_TRANSPORT_CHANNEL_DATA_CHANNEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Channel state. */
typedef enum nethernet_data_channel_state {
    NETHERNET_DATA_CHANNEL_CONNECTING = 0, /**< Opened locally; the peer has not acknowledged it yet. */
    NETHERNET_DATA_CHANNEL_OPEN,           /**< Acknowledged or opened by the peer. */
    NETHERNET_DATA_CHANNEL_CLOSING,        /**< Stream reset requested. */
    NETHERNET_DATA_CHANNEL_CLOSED,         /**< Gone; reported once. */
} nethernet_data_channel_state;

/** @brief Channel; owned by its registry. */
typedef struct nethernet_data_channel {
    struct nethernet_data_channel *next; /**< Next channel of the registry. */
    uint16_t stream;                     /**< SCTP stream in both directions. */
    uint8_t channel_type;                /**< A nethernet_dcep_channel_type value. */
    uint32_t reliability;                /**< Retransmissions or lifetime, by channel type. */
    nethernet_data_channel_state state;  /**< Current state. */
    bool local;                          /**< Opened by this side. */
    bool reset_requested;                /**< The outgoing stream reset was requested. */
    size_t label_size;                   /**< Label size. */
    uint8_t label[];                     /**< Label, not terminated. */
} nethernet_data_channel;

/** @brief Returns the label bytes; see nethernet_data_channel::label_size. */
const uint8_t *nethernet_data_channel_label(const nethernet_data_channel *channel);

/**
 * @brief Compares the label with a C string.
 *
 * @param channel Channel.
 * @param label   Expected label.
 * @return True when they are equal.
 */
bool nethernet_data_channel_label_equals(const nethernet_data_channel *channel, const char *label);

#endif /* NETHERNET_TRANSPORT_CHANNEL_DATA_CHANNEL_H */
