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
 * @file websocket_client.h
 * @brief WebSocket client over TCP or TLS, with name resolution, opening handshake and automatic pongs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_WEBSOCKET_WEBSOCKET_CLIENT_H
#define NETHERNET_WEB_WEBSOCKET_WEBSOCKET_CLIENT_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/worker.h"
#include "security/tls/tls_profile.h"
#include "web/websocket/websocket_frame.h"

/** @brief Opaque client. */
typedef struct nethernet_websocket_client nethernet_websocket_client;

/** @brief Client callbacks; they run on the client worker. */
typedef struct nethernet_websocket_client_events {
    /**
     * @brief The handshake completed; messages may be sent.
     *
     * @param context Value given to nethernet_websocket_client_connect().
     */
    void (*on_open)(void *context);

    /**
     * @brief A text or binary message arrived.
     *
     * @param context Value given to nethernet_websocket_client_connect().
     * @param opcode  NETHERNET_WEBSOCKET_TEXT or NETHERNET_WEBSOCKET_BINARY.
     * @param data    Payload, valid during the call.
     * @param size    Payload size.
     */
    void (*on_message)(void *context, nethernet_websocket_opcode opcode, const uint8_t *data, size_t size);

    /**
     * @brief Final callback; the client is gone when it returns. Not called after nethernet_websocket_client_close().
     *
     * @param context    Value given to nethernet_websocket_client_connect().
     * @param reason     NETHERNET_STATUS_CLOSED when the server closed, or the failure.
     * @param close_code Close code sent by the server, or zero.
     */
    void (*on_closed)(void *context, nethernet_status reason, uint16_t close_code);
} nethernet_websocket_client_events;

/** @brief Connection settings; strings are copied. */
typedef struct nethernet_websocket_client_setup {
    const char *url;                  /**< "ws://" or "wss://" URL. */
    const char *subprotocol;          /**< Subprotocol requested, or null. */
    const char *headers;              /**< Further header lines of the handshake, each ending with CRLF, or null. */
    const nethernet_tls_profile *tls; /**< Client profile, required for wss; it must outlive the client. */
    size_t message_limit;             /**< Largest message accepted. */
    uint32_t connect_timeout_ms;      /**< Deadline for resolution, connection and handshake. */
} nethernet_websocket_client_setup;

/**
 * @brief Starts a connection. Worker thread only.
 *
 * @param resolver   Name resolver.
 * @param worker     Owning worker.
 * @param allocator  Provider; must outlive the client.
 * @param setup      Settings.
 * @param events     Callbacks; copied.
 * @param context    Argument of the callbacks.
 * @param out_client Receives the client.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_websocket_client_connect(nethernet_name_resolver *resolver, nethernet_worker *worker,
                                                    const nethernet_allocator *allocator,
                                                    const nethernet_websocket_client_setup *setup,
                                                    const nethernet_websocket_client_events *events, void *context,
                                                    nethernet_websocket_client **out_client);

/**
 * @brief Sends one message. Worker thread only, after on_open.
 *
 * @param client Client.
 * @param opcode NETHERNET_WEBSOCKET_TEXT or NETHERNET_WEBSOCKET_BINARY.
 * @param data   Payload.
 * @param size   Payload size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE before on_open, NETHERNET_STATUS_OUT_OF_MEMORY or the
 * statuses
 *         of the stream.
 */
nethernet_status nethernet_websocket_client_send(nethernet_websocket_client *client, nethernet_websocket_opcode opcode,
                                                 const void *data, size_t size);

/**
 * @brief Sends a close frame and releases the client; no callback runs afterwards. Callable from the callbacks.
 *
 * @param client Client; null is ignored.
 */
void nethernet_websocket_client_close(nethernet_websocket_client *client);

#endif /* NETHERNET_WEB_WEBSOCKET_WEBSOCKET_CLIENT_H */
