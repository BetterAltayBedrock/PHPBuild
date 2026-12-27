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
 * @file xbox_session_publisher.h
 * @brief Xbox Live multiplayer session that lets friends find and join a world, kept alive through real-time activity.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SESSION_PUBLISHER_H
#define NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SESSION_PUBLISHER_H

#include <stdint.h>

#include "nethernet/status.h"
#include "nethernet/xbox.h"
#include "signaling/xbox/account/xbox_account_record.h"

#define NETHERNET_XBOX_SERVICE_CONFIG_ID "4fc10100-5f7a-4470-899b-280835760c07" /**< Minecraft service configuration. */
#define NETHERNET_XBOX_SESSION_TEMPLATE  "MinecraftLobby"                       /**< Session template. */
#define NETHERNET_XBOX_RTA_SUBPROTOCOL   "rta.xboxlive.com.V2"                  /**< Real-time activity subprotocol. */

/** @brief World shown to friends. */
typedef struct nethernet_xbox_world {
    const char *host_name;                       /**< Name shown for the host. */
    const char *world_name;                      /**< World name. */
    const char *version;                         /**< Game version. */
    int32_t protocol;                            /**< Protocol version. */
    int32_t players;                             /**< Players online. */
    int32_t max_players;                         /**< Player limit. */
    int32_t game_type;                           /**< 0 survival, 1 creative, 2 adventure. */
    uint64_t network_id;                         /**< Network ID reachable through signaling. */
    nethernet_xbox_joinability joinability;      /**< Who may join. */
    nethernet_xbox_signaling_protocol signaling; /**< Protocol of the signaling connection that serves the world. */
} nethernet_xbox_world;

/** @brief Opaque publisher. */
typedef struct nethernet_xbox_session_publisher nethernet_xbox_session_publisher;

/**
 * @brief Publishes the session once the account is signed in and keeps it until closed. Account worker only.
 *
 * @param account       Account; a reference is held.
 * @param world         World; copied.
 * @param out_publisher Receives the publisher.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_xbox_session_publisher_open(nethernet_xbox_account *account,
                                                       const nethernet_xbox_world *world,
                                                       nethernet_xbox_session_publisher **out_publisher);

/** @brief Replaces the world shown; published at once when the session exists. */
void nethernet_xbox_session_publisher_update(nethernet_xbox_session_publisher *publisher,
                                             const nethernet_xbox_world *world);

/**
 * @brief Closes the real-time activity connection, after which the service ends the session, and releases the
 * publisher; null is ignored.
 */
void nethernet_xbox_session_publisher_close(nethernet_xbox_session_publisher *publisher);

#endif /* NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SESSION_PUBLISHER_H */
