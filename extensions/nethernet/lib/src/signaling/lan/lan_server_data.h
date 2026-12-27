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
 * @file lan_server_data.h
 * @brief Server data carried by LAN discovery responses (format version 7).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_LAN_LAN_SERVER_DATA_H
#define NETHERNET_SIGNALING_LAN_LAN_SERVER_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

#define NETHERNET_LAN_SERVER_DATA_VERSION 7u   /**< Format version written and accepted. */
#define NETHERNET_LAN_TEXT_LIMIT          255u /**< Longest text field kept. */
#define NETHERNET_LAN_CONNECTION_TYPE     4    /**< Connection type announced for NetherNet over the LAN. */

/** @brief Decoded server data; text fields are terminated. */
typedef struct nethernet_lan_server_data {
    char name[NETHERNET_LAN_TEXT_LIMIT + 1];    /**< Server name. */
    int32_t protocol;                           /**< Bedrock protocol version. */
    char version[NETHERNET_LAN_TEXT_LIMIT + 1]; /**< Game version text. */
    char level[NETHERNET_LAN_TEXT_LIMIT + 1];   /**< World name. */
    int32_t players;                            /**< Players online. */
    int32_t max_players;                        /**< Player limit. */
    int32_t game_type;                          /**< 0 survival, 1 creative, 2 adventure. */
    bool editor_world;                          /**< The world is open in the editor. */
    bool hardcore;                              /**< Hardcore world. */
    bool accepts_online_auth;                   /**< Players signed in to the service may join. */
    bool accepts_self_signed_auth;              /**< Players signed in to no service may join. */
    char nonce[NETHERNET_LAN_TEXT_LIMIT + 1];   /**< Opaque nonce; usually empty. */
    int32_t connection_type;                    /**< NETHERNET_LAN_CONNECTION_TYPE for NetherNet. */
} nethernet_lan_server_data;

/**
 * @brief Encodes server data.
 *
 * @param data     Values.
 * @param out      Destination; may be null to measure.
 * @param capacity Destination size.
 * @param out_size Receives the size needed, also when the destination is too small.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_lan_server_data_write(const nethernet_lan_server_data *data, uint8_t *out, size_t capacity,
                                                 size_t *out_size);

/**
 * @brief Decodes server data; longer text is refused rather than cut.
 *
 * @param bytes Encoded data.
 * @param size  Data size.
 * @param out   Receives the values.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED for another version, truncated fields or trailing bytes.
 */
nethernet_status nethernet_lan_server_data_read(const uint8_t *bytes, size_t size, nethernet_lan_server_data *out);

#endif /* NETHERNET_SIGNALING_LAN_LAN_SERVER_DATA_H */
