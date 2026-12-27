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
 * @file lan.h
 * @brief LAN form: discovery of games on the local network and sessions negotiated over UDP datagrams.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_LAN_H
#define NETHERNET_LAN_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/dial.h"
#include "nethernet/linkage.h"
#include "nethernet/relay.h"
#include "nethernet/listener.h"
#include "nethernet/runtime.h"
#include "nethernet/session.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief A game found by a scan. */
typedef struct nethernet_lan_server {
    uint64_t network_id;                 /**< Network ID to dial. */
    nethernet_address address;           /**< LAN signaling address of the game. */
    nethernet_announcement announcement; /**< Name, version, world and player counts; strings valid during the call. */
    bool editor_world;                   /**< The world is open in the editor. */
    bool hardcore;                       /**< Hardcore world. */
    bool accepts_online_auth;            /**< Players signed in to the service may join. */
    bool accepts_self_signed_auth;       /**< Players signed in to no service may join. */
} nethernet_lan_server;

/** @brief Scan settings. */
typedef struct nethernet_lan_scan_config {
    nethernet_address local_address;     /**< UDP bind of the scan. */
    nethernet_address broadcast_address; /**< Destination of the discovery requests. */
    uint32_t duration_ms;                /**< Length of the scan. */
    uint32_t interval_ms;                /**< Interval between requests. */
} nethernet_lan_scan_config;

/**
 * @brief Reports a game; each network ID is reported once per scan, and at most 256 of them. Runs on a worker.
 *
 * @param server Game, valid during the call.
 * @param user   Value given to nethernet_lan_scan().
 */
typedef void (*nethernet_lan_server_function)(const nethernet_lan_server *server, void *user);

/**
 * @brief Reports the end of a scan. Runs on a worker.
 *
 * @param status NETHERNET_STATUS_OK, or why the scan could not run.
 * @param user   Value given to nethernet_lan_scan().
 */
typedef void (*nethernet_lan_scan_done_function)(nethernet_status status, void *user);

/**
 * @brief Fills @p config with defaults: bind 0.0.0.0 on a free port, broadcast to 255.255.255.255:7551, three
 * seconds with a request every second.
 *
 * @param config Settings to initialize; null is ignored.
 */
NETHERNET_API void nethernet_lan_scan_config_init(nethernet_lan_scan_config *config);

/**
 * @brief Looks for games on the local network. Any thread.
 *
 * @param runtime   Runtime.
 * @param config    Settings; copied.
 * @param on_server Receives each game.
 * @param on_done   Called once at the end.
 * @param user      Argument of the callbacks.
 * @return NETHERNET_STATUS_OK when started, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_lan_scan(nethernet_runtime *runtime,
                                                                      const nethernet_lan_scan_config *config,
                                                                      nethernet_lan_server_function on_server,
                                                                      nethernet_lan_scan_done_function on_done,
                                                                      void *user);

/** @brief LAN dial settings. */
typedef struct nethernet_lan_dial_config {
    nethernet_address server_address;          /**< LAN signaling address of the game, as reported by a scan. */
    uint64_t server_network_id;                /**< Network ID of the game. */
    uint64_t network_id;                       /**< Own network ID; zero picks a random one. */
    nethernet_address signaling_address;       /**< UDP bind of the negotiation datagrams. */
    nethernet_address local_address;           /**< UDP bind of the session. */
    nethernet_session_limits limits;           /**< Session limits. */
    nethernet_session_events events;           /**< Session callbacks. */
    const char *player_token;                  /**< Multiplayer token of the authentication service, or null. */
    const uint8_t *player_key;                 /**< Key named by the token; required with a token, otherwise
                                                    optional. */
    const char *player_domain;                 /**< Issuer of the token. */
    nethernet_host_trust_function trust_host;  /**< Decision on a host key; null trusts every key, and a host that
                                                    shows none. With it a host without identity is refused. */
    void *trust_user;                          /**< Argument of @c trust_host. */
    uint32_t signaling_timeout_ms;             /**< Time allowed for the answer. */
    const nethernet_turn_server *turn_servers; /**< TURN servers for a relayed candidate, or null. */
    size_t turn_server_count;                  /**< Number of servers, at most NETHERNET_TURN_SERVER_LIMIT. */
    bool relay_only;                           /**< Announce and use only the relayed candidate. */
} nethernet_lan_dial_config;

/**
 * @brief Fills @p config with defaults: random network ID, datagrams and session on 0.0.0.0 with free ports,
 * default limits and a ten-second answer deadline.
 *
 * @param config Settings to initialize; null is ignored.
 */
NETHERNET_API void nethernet_lan_dial_config_init(nethernet_lan_dial_config *config);

/**
 * @brief Opens a session to a game on the local network; the outcome arrives through the session callbacks,
 * failures with NETHERNET_CLOSE_SIGNALING_FAILED or NETHERNET_CLOSE_IDENTITY_REJECTED. When no session could be created
 * at all, on_closed runs once with a null session. Any thread.
 *
 * @param runtime Runtime.
 * @param config  Settings; copied.
 * @return NETHERNET_STATUS_OK when started, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_lan_dial(nethernet_runtime *runtime,
                                                                      const nethernet_lan_dial_config *config);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_LAN_H */
