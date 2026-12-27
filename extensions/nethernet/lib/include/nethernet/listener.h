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
 * @file listener.h
 * @brief Host side: accepts NetherNet sessions announced through endpoint signaling (HTTP or HTTPS).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_LISTENER_H
#define NETHERNET_LISTENER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/linkage.h"
#include "nethernet/relay.h"
#include "nethernet/runtime.h"
#include "nethernet/session.h"
#include "nethernet/status.h"
#include "nethernet/xbox.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Opaque listener handle. */
typedef struct nethernet_listener nethernet_listener;

#define NETHERNET_IDENTITY_KEY_SIZE        48u /**< Private scalar of a P-384 identity key. */
#define NETHERNET_IDENTITY_THUMBPRINT_SIZE 32u /**< SHA-256 thumbprint of an identity public key (RFC 7638). */

/** @brief Version of the game the library presents itself as to the Minecraft services. */
#define NETHERNET_GAME_VERSION "1.26.60"

/** @brief Discovery document of the Minecraft services that names the authentication service. */
#define NETHERNET_SERVICE_DISCOVERY_URL                                                                                \
    "https://client.discovery.minecraft-services.net/api/v1.0/discovery/MinecraftPE/builds/" NETHERNET_GAME_VERSION

/** @brief Server description returned by GET /v1/join. */
typedef struct nethernet_announcement {
    const char *name;    /**< Server name. */
    int32_t protocol;    /**< Bedrock protocol version. */
    const char *version; /**< Game version text, such as "1.26.50". */
    const char *level;   /**< World name. */
    int32_t players;     /**< Players online. */
    int32_t max_players; /**< Player limit. */
    int32_t game_type;   /**< 0 survival, 1 creative, 2 adventure. */
} nethernet_announcement;

/** @brief A peer asking to join. */
typedef struct nethernet_join_request {
    nethernet_signaling_form form;    /**< Signaling form used. */
    const char *network_id;           /**< Network ID from the request path. */
    nethernet_address signaling_peer; /**< Address of the signaling connection. */
    bool player_verified;             /**< The player identity was signed by the authentication service. */
    const char *player_claims;        /**< Claims of the player token as JSON, or null without identity. When
                                           @c player_verified is false the player wrote them: names and IDs in them
                                           prove nothing. */
    size_t player_claims_size;        /**< Size of the claims. */
} nethernet_join_request;

/** @brief Listener callbacks; they run on the listener's signaling worker. */
typedef struct nethernet_listener_events {
    /**
     * @brief The listener is serving, or failed to start and will close.
     *
     * @param listener Listener.
     * @param status   NETHERNET_STATUS_OK, NETHERNET_STATUS_CLOSED when closed before starting, or why it could not
     * start.
     * @param user     Value of @c user.
     */
    void (*on_ready)(nethernet_listener *listener, nethernet_status status, void *user);

    /**
     * @brief Decides on a join request.
     *
     * @param listener   Listener.
     * @param request    Request, valid during the call.
     * @param out_events Callbacks of the session to create; the session runs on another worker.
     * @param user       Value of @c user.
     * @return True to accept.
     */
    bool (*on_join)(nethernet_listener *listener, const nethernet_join_request *request,
                    nethernet_session_events *out_events, void *user);

    /**
     * @brief Final callback after nethernet_listener_close() or a failed start; the handle dies when it returns.
     *
     * @param listener Listener.
     * @param user     Value of @c user.
     */
    void (*on_closed)(nethernet_listener *listener, void *user);

    /** @brief Value passed to the callbacks. */
    void *user;
} nethernet_listener_events;

#define NETHERNET_LISTENER_OFFER_RATE_LIMIT       100000u /**< Highest offer rate of the settings. */
#define NETHERNET_LISTENER_OFFER_RATE_PER_ADDRESS 5u      /**< Default of @c offer_rate_per_address. */
#define NETHERNET_LISTENER_OFFER_RATE_TOTAL       30u     /**< Default of @c offer_rate_total. */

/**
 * @brief Listener settings.
 *
 * Checking the identity of a player takes milliseconds of the signaling worker, so offers are counted before any
 * signature is checked. One past a rate gets 429 over endpoint signaling and no answer over the other forms; an offer
 * that waits for the service keys counts once.
 */
typedef struct nethernet_listener_config {
    nethernet_address session_address; /**< UDP bind of the sessions; a non-zero port is the base of one port per
                                            worker, all of which must be below 65536. */
    const nethernet_address *public_addresses; /**< Public addresses announced as candidates, or null. */
    size_t public_address_count;               /**< Number of public addresses. */
    const char *const *stun_servers; /**< "stun:host[:port]" or "turn:host[:port]" URLs asked for the public address. */
    size_t stun_server_count;        /**< Number of URLs, at most four; the Xbox form adds the service's servers. */
    const nethernet_turn_server *turn_servers; /**< TURN servers whose allocations add relayed candidates, or null. */
    size_t turn_server_count;                  /**< Number of servers, at most four; the Xbox form adds the
                                                    service's. */
    bool relay_only; /**< Announce and use only relayed candidates, hiding the host's addresses; joins are refused while
                          the session port has no allocation. Requires TURN servers or the Xbox form. */
    nethernet_session_limits limits;             /**< Limits of every session. */
    uint32_t max_sessions;                       /**< Most sessions open at once. */
    uint32_t offer_rate_per_address;             /**< Most offers a second from one IPv4 address or one IPv6 /64
                                                      prefix over endpoint and LAN signaling, with bursts of as many;
                                                      zero for no limit. Offers of the Xbox form come through the
                                                      service without the address of the player, so only the total
                                                      limits them. */
    uint32_t offer_rate_total;                   /**< Most offers a second from all players over each signaling form,
                                                      with bursts of as many; zero for no limit. Only offers within
                                                      offer_rate_per_address count, and each form has its own count, so
                                                      neither one address nor a flood over the LAN, where sources can be
                                                      forged, keeps the players of the endpoint out. An offer costs
                                                      several milliseconds of the signaling worker for its identity
                                                      check, so the default keeps a flood to about a fifth of that
                                                      thread; raise it on a server where more players arrive at
                                                      once. */
    bool serve_endpoint;                         /**< Accept offers through endpoint signaling (HTTP or HTTPS). */
    nethernet_address endpoint_address;          /**< HTTP or HTTPS bind of endpoint signaling. */
    bool serve_lan;                              /**< Answer LAN discovery and accept LAN offers. */
    nethernet_address lan_address;               /**< UDP bind of LAN signaling. */
    uint64_t network_id;                         /**< Network ID for LAN and Xbox signaling; zero picks a random one. */
    bool serve_xbox;                             /**< Accept offers through the Minecraft signaling service. */
    nethernet_xbox_account *xbox_account;        /**< Signed-in account for the Xbox form, on the same runtime. */
    bool publish_xbox_session;                   /**< Publish an Xbox Live session so friends can find the world. */
    nethernet_xbox_joinability xbox_joinability; /**< Who may find and join the published session. */
    nethernet_xbox_signaling_protocol xbox_signaling; /**< Protocol of the Xbox form; JSON-RPC unless changed. */
    const char *tls_certificate_pem;                  /**< PEM chain for HTTPS, or null for plain HTTP. */
    const char *tls_private_key_pem;                  /**< PEM key for HTTPS. */
    const uint8_t *identity_key;                      /**< NETHERNET_IDENTITY_KEY_SIZE bytes of the long-lived host
                                                           key. */
    const char *identity_domain;                      /**< Domain shown in the host identity. */
    const char *service_keys_jwks;       /**< JWK Set of the authentication service to use instead of downloading. */
    bool download_service_keys;          /**< Download and renew the service keys; ignored with service_keys_jwks. */
    const char *service_discovery_url;   /**< Discovery document that names the authentication service; an https URL. */
    const char *service_issuer;          /**< Issuer required in player tokens; null takes it from discovery. Must be an
                                              https URL when the keys are downloaded. */
    const char *trust_anchors_pem;       /**< Authorities trusted for the downloads; null uses the system store. */
    uint32_t service_keys_refresh_ms;    /**< Interval between renewals of the downloaded keys. */
    bool require_player_identity;        /**< Refuse offers without an identity verified by the service. */
    nethernet_announcement announcement; /**< Initial announcement; strings are copied. */
} nethernet_listener_config;

/**
 * @brief Fills @p config with defaults: sessions on 0.0.0.0 with ephemeral ports, endpoint on 0.0.0.0:7551 over
 * HTTP, LAN off with its socket on 0.0.0.0:7551 when enabled, default limits, 4096 sessions, 5 offers a second per
 * address and 30 in total, identity domain "self", service keys downloaded through the Minecraft discovery service
 * and renewed every 30 minutes, and an empty announcement.
 *
 * @param config Settings to initialize; null is ignored.
 */
NETHERNET_API void nethernet_listener_config_init(nethernet_listener_config *config);

/**
 * @brief Starts a listener; on_ready reports the outcome. Any thread.
 *
 * @param runtime      Runtime that runs the listener; it must outlive the listener.
 * @param config       Settings; copied.
 * @param events       Callbacks; copied.
 * @param out_listener Receives the handle.
 * @return NETHERNET_STATUS_OK when starting, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_listener_create(nethernet_runtime *runtime,
                                                                             const nethernet_listener_config *config,
                                                                             const nethernet_listener_events *events,
                                                                             nethernet_listener **out_listener);

/**
 * @brief Stops accepting and closes every session with NETHERNET_CLOSE_RUNTIME_SHUTDOWN; on_closed follows. Any thread.
 *
 * @param listener Listener.
 */
NETHERNET_API void nethernet_listener_close(nethernet_listener *listener);

/**
 * @brief Replaces the announcement served by GET /v1/join. Any thread.
 *
 * @param listener     Listener.
 * @param announcement New values; copied.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_listener_set_announcement(
    nethernet_listener *listener, const nethernet_announcement *announcement);

/** @brief Returns the bound endpoint address with its actual port; valid from on_ready. */
NETHERNET_API nethernet_address nethernet_listener_endpoint_address(const nethernet_listener *listener);

/** @brief Returns the bound LAN signaling address with its actual port; valid from on_ready. */
NETHERNET_API nethernet_address nethernet_listener_lan_address(const nethernet_listener *listener);

/** @brief Returns the network ID the listener uses for LAN and Xbox signaling. Any thread. */
NETHERNET_API uint64_t nethernet_listener_network_id(const nethernet_listener *listener);

/**
 * @brief Generates a new identity key to store and reuse across restarts.
 *
 * @param out_key Receives NETHERNET_IDENTITY_KEY_SIZE bytes.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_identity_key_generate(uint8_t out_key[
    NETHERNET_IDENTITY_KEY_SIZE]);

/**
 * @brief Computes the thumbprint players pin for an identity key, to publish on a trusted page.
 *
 * @param key            Private key.
 * @param out_thumbprint Receives NETHERNET_IDENTITY_THUMBPRINT_SIZE bytes.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_identity_key_thumbprint(
    const uint8_t key[NETHERNET_IDENTITY_KEY_SIZE], uint8_t out_thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE]);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_LISTENER_H */
