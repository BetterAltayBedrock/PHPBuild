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
 * @file dial.h
 * @brief Client side: opens NetherNet sessions to hosts through endpoint signaling.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_DIAL_H
#define NETHERNET_DIAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/linkage.h"
#include "nethernet/relay.h"
#include "nethernet/listener.h"
#include "nethernet/runtime.h"
#include "nethernet/session.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

/**
 * @brief Decides whether to trust a host key seen over plain HTTP (trust on first use).
 *
 * @param thumbprint RFC 7638 SHA-256 thumbprint of the host key.
 * @param domain     Domain claimed by the host, untrusted text.
 * @param user       Value of nethernet_endpoint_dial_config::trust_user.
 * @return True to continue.
 */
typedef bool (*nethernet_host_trust_function)(const uint8_t thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE],
                                              const char *domain, void *user);

/** @brief Dial settings. */
typedef struct nethernet_endpoint_dial_config {
    nethernet_address server_address; /**< Endpoint address of the host. */
    const char *host;                 /**< Host header and TLS server name. */
    bool https;                       /**< Use HTTPS; the host identity is then trusted through TLS. */
    const char *tls_anchors_pem;      /**< Trusted authorities in PEM for HTTPS; null trusts those of the system. */
    const char *network_id;           /**< Network ID placed in the request path; null picks a random one. */
    nethernet_address local_address;  /**< UDP bind of the session. */
    nethernet_session_limits limits;  /**< Session limits. */
    nethernet_session_events events;  /**< Session callbacks; the session reaches the application through them. */
    const char *player_token;  /**< Multiplayer token of the authentication service, or null for a self-signed one. */
    const uint8_t *player_key; /**< NETHERNET_IDENTITY_KEY_SIZE bytes of the key named by the token's "cpk"; required
                                    with a token, otherwise null generates a key for this dial. */
    const char *player_domain; /**< Issuer of the token, placed in the identity. */
    nethernet_host_trust_function trust_host;  /**< Decision over plain HTTP; null trusts every key. */
    void *trust_user;                          /**< Argument of @c trust_host. */
    uint32_t signaling_timeout_ms;             /**< Deadline of the HTTP exchange. */
    const nethernet_turn_server *turn_servers; /**< TURN servers for a relayed candidate, or null. */
    size_t turn_server_count;                  /**< Number of servers, at most NETHERNET_TURN_SERVER_LIMIT. */
    bool relay_only;                           /**< Announce and use only the relayed candidate; the offer waits for
                                                    it. */
} nethernet_endpoint_dial_config;

/** @brief Reports the outcome of nethernet_endpoint_query(). */
typedef void (*nethernet_announcement_function)(nethernet_status status, const nethernet_announcement *announcement,
                                                void *user);

/**
 * @brief Fills @p config with defaults: HTTP, random network ID, UDP on 0.0.0.0, default limits, 10 s deadline.
 *
 * @param config Settings to initialize; null is ignored.
 */
NETHERNET_API void nethernet_endpoint_dial_config_init(nethernet_endpoint_dial_config *config);

/**
 * @brief Opens a session to a host. Any thread.
 *
 * The session is created on a worker and reported through its callbacks: on_open when both channels are open,
 * or on_closed with NETHERNET_CLOSE_SIGNALING_FAILED or NETHERNET_CLOSE_IDENTITY_REJECTED when the exchange fails. When
 * no session could be created at all, on_closed runs once with a null session.
 *
 * @param runtime Runtime that runs the session.
 * @param config  Settings; copied.
 * @return NETHERNET_STATUS_OK when started, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_endpoint_dial(
    nethernet_runtime *runtime, const nethernet_endpoint_dial_config *config);

/** @brief Where nethernet_endpoint_query() asks for an announcement. */
typedef struct nethernet_endpoint_query_config {
    nethernet_address server_address; /**< Endpoint address of the host. */
    const char *host;                 /**< Host header and TLS server name. */
    bool https;                       /**< Use HTTPS. */
    const char *tls_anchors_pem;      /**< Trusted authorities in PEM for HTTPS; null trusts those of the system. */
    uint32_t timeout_ms;              /**< Deadline of the exchange. */
} nethernet_endpoint_query_config;

/**
 * @brief Fills @p config with defaults: HTTP and a 10 s deadline.
 *
 * @param config Settings to initialize; null is ignored.
 */
NETHERNET_API void nethernet_endpoint_query_config_init(nethernet_endpoint_query_config *config);

/**
 * @brief Reads the announcement of a host with GET /v1/join. Any thread.
 *
 * @param runtime  Runtime.
 * @param config   Where to ask; copied.
 * @param callback Outcome consumer, called once on a worker.
 * @param user     Argument of @p callback.
 * @return NETHERNET_STATUS_OK when started, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_endpoint_query(
    nethernet_runtime *runtime, const nethernet_endpoint_query_config *config, nethernet_announcement_function callback,
    void *user);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_DIAL_H */
