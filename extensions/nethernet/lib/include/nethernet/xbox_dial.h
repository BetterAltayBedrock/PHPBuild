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
 * @file xbox_dial.h
 * @brief Xbox form on the client side: sessions to a network ID negotiated through the Minecraft signaling service.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_XBOX_DIAL_H
#define NETHERNET_XBOX_DIAL_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/dial.h"
#include "nethernet/linkage.h"
#include "nethernet/relay.h"
#include "nethernet/session.h"
#include "nethernet/status.h"
#include "nethernet/xbox.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Xbox dial settings. */
typedef struct nethernet_xbox_dial_config {
    nethernet_xbox_account *account;             /**< Signed-in account, on the same runtime. */
    nethernet_xbox_signaling_protocol signaling; /**< Protocol spoken with the signaling service. */
    const char *server_network_id;               /**< Signaling address of the host, as published in its session: the
                                                      "PmsgId" with JSON-RPC, the "NetherNetId" with the WebSocket
                                                      protocol. */
    const char *network_id;                      /**< Own network ID; null picks a random one. */
    nethernet_address local_address;             /**< UDP bind of the session. */
    nethernet_session_limits limits;             /**< Session limits. */
    nethernet_session_events events;             /**< Session callbacks. */
    bool service_identity;                       /**< Prove the player with a token of the authentication service. */
    nethernet_host_trust_function trust_host;    /**< Decision on a host key; null trusts every key, and a host that
                                                      shows none. With it a host without identity is refused. */
    void *trust_user;                            /**< Argument of @c trust_host. */
    uint32_t signaling_timeout_ms;               /**< Time allowed for sign-in, connection and answer. */
    const nethernet_turn_server *turn_servers;   /**< TURN servers besides those of the service, or null. */
    size_t turn_server_count;                    /**< Number of servers, at most NETHERNET_TURN_SERVER_LIMIT. */
    bool relay_only;                             /**< Announce and use only the relayed candidate. */
} nethernet_xbox_dial_config;

/**
 * @brief Fills @p config with defaults: JSON-RPC signaling, random network ID, UDP on 0.0.0.0, default limits, a
 * service identity and a thirty-second deadline.
 *
 * @param config Settings to initialize; null is ignored.
 */
NETHERNET_API void nethernet_xbox_dial_config_init(nethernet_xbox_dial_config *config);

/**
 * @brief Opens a session to a host reachable through the Minecraft signaling service. The sign-in and the signaling
 * run on the worker of the account; the session runs on one of the workers of the runtime, taken in turn, and its
 * callbacks run there. The outcome arrives through the session callbacks, failures with
 * NETHERNET_CLOSE_SIGNALING_FAILED or NETHERNET_CLOSE_IDENTITY_REJECTED; when no session could be created, on_closed
 * runs once with a null session. Any thread.
 *
 * @param runtime Runtime of the account.
 * @param config  Settings; copied.
 * @return NETHERNET_STATUS_OK when started, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_xbox_dial(nethernet_runtime *runtime,
                                                                       const nethernet_xbox_dial_config *config);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_XBOX_DIAL_H */
