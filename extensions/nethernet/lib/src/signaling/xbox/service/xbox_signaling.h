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
 * @file xbox_signaling.h
 * @brief Connection to the Minecraft signaling service, JSON-RPC or WebSocket, kept open with pings and reconnects.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SIGNALING_H
#define NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SIGNALING_H

#include "nethernet/status.h"
#include "nethernet/xbox.h"
#include "signaling/negotiation/negotiation_signal.h"
#include "signaling/xbox/account/xbox_account_record.h"
#include "signaling/xbox/service/xbox_signaling_message.h"

#define NETHERNET_XBOX_SIGNALING_PING_MS       15000u /**< Interval between keep-alives. */
#define NETHERNET_XBOX_SIGNALING_MESSAGE_LIMIT 65536u /**< Largest message accepted. */

/** @brief Opaque connection. */
typedef struct nethernet_xbox_signaling nethernet_xbox_signaling;

/** @brief Receivers; they run on the account worker. */
typedef struct nethernet_xbox_signaling_events {
    /**
     * @brief The connection is open, after the first connection and after each reconnection. May be null.
     *
     * @param context Value given to nethernet_xbox_signaling_open().
     */
    void (*on_connected)(void *context);

    /**
     * @brief A signal from another player.
     *
     * @param context    Value given to nethernet_xbox_signaling_open().
     * @param from       Signaling address of the sender, to answer it: its messaging ID with JSON-RPC, its network
     *                   ID with the WebSocket protocol.
     * @param network_id Network ID of the sender; it may be empty with JSON-RPC when the sender left it out.
     * @param signal     Signal; its data is valid during the call.
     */
    void (*on_signal)(void *context, const char *from, const char *network_id,
                      const nethernet_negotiation_signal *signal);

    /**
     * @brief Relay credentials arrived: once per connection, and again before they expire with JSON-RPC. May be
     * null.
     *
     * @param context Value given to nethernet_xbox_signaling_open().
     * @param servers Credentials, valid during the call.
     */
    void (*on_credentials)(void *context, const nethernet_ice_servers *servers);
} nethernet_xbox_signaling_events;

/**
 * @brief Opens the connection once the account is signed in, and reconnects with backoff when it drops.
 * Account worker only.
 *
 * @param account       Account; a reference is held.
 * @param protocol      Protocol spoken with the service.
 * @param network_id    Own network ID, as text.
 * @param events        Receivers; copied.
 * @param context       Argument of the receivers.
 * @param out_signaling Receives the connection.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_xbox_signaling_open(nethernet_xbox_account *account,
                                               nethernet_xbox_signaling_protocol protocol, const char *network_id,
                                               const nethernet_xbox_signaling_events *events, void *context,
                                               nethernet_xbox_signaling **out_signaling);

/** @brief Closes the connection; no receiver runs afterwards. Null is ignored. Account worker only. */
void nethernet_xbox_signaling_close(nethernet_xbox_signaling *signaling);

/**
 * @brief Sends a signal to another player.
 *
 * @param signaling Connection.
 * @param to        Signaling address of the receiver: its messaging ID with JSON-RPC, its network ID with the
 *                  WebSocket protocol.
 * @param signal    Signal.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE while disconnected, or a sending failure.
 */
nethernet_status nethernet_xbox_signaling_send(nethernet_xbox_signaling *signaling, const char *to,
                                               const nethernet_negotiation_signal *signal);

#endif /* NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SIGNALING_H */
