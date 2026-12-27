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
 * @file listener_record.h
 * @brief Internal layout of a listener and the functions shared by its source files.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_LISTENER_LISTENER_RECORD_H
#define NETHERNET_API_LISTENER_LISTENER_RECORD_H

#include "nethernet/listener.h"
#include "nethernet/relay.h"
#include "api/listener/listener_gate.h"
#include "api/session/session_credentials.h"
#include "api/session/session_port.h"
#include "core/concurrency/atomic.h"
#include "platform/runtime/worker_task.h"
#include "security/crypto/signing_key.h"
#include "security/jose/jwk_set.h"
#include "security/tls/tls_profile.h"
#include "signaling/authorization/service_key_cache.h"
#include "signaling/endpoint/endpoint_announcement.h"
#include "signaling/negotiation/negotiation_signal.h"
#include "transport/ice/ice_server_url.h"
#include "transport/turn/relay_server.h"
#include "web/http/http_server.h"

#define NETHERNET_LISTENER_PUBLIC_LIMIT        4u    /**< Public addresses kept. */
#define NETHERNET_LISTENER_STUN_LIMIT          4u    /**< STUN servers of the configuration. */
#define NETHERNET_LISTENER_IDENTITY_LIFETIME_S 86400 /**< Validity of the host identity token. */
#define NETHERNET_LISTENER_CLOCK_LEEWAY_S      60    /**< Clock skew tolerated on player tokens. */
#define NETHERNET_LISTENER_PARKED_LIMIT        64u   /**< Joins kept waiting for a key download. */
#define NETHERNET_LISTENER_PARKED_WAIT_MS      5000u /**< Longest wait of a join for a key download. */

#define NETHERNET_LISTENER_HTTP_REQUEST_LIMIT           65536u /**< Largest request: an offer has a few kilobytes and
                                                                    an identity within its own limit. */
#define NETHERNET_LISTENER_HTTP_REQUEST_TIMEOUT_MS      10000u /**< Time to receive a whole request. */
#define NETHERNET_LISTENER_HTTP_CONNECTION_LIMIT        1024u  /**< Connections open at once. */
#define NETHERNET_LISTENER_HTTP_CONNECTIONS_PER_ADDRESS 16u    /**< Most of them from one address or IPv6 /64. */

typedef struct nethernet_listener_parked_join nethernet_listener_parked_join;
typedef struct nethernet_listener_lan nethernet_listener_lan;
typedef struct nethernet_listener_xbox nethernet_listener_xbox;
typedef struct nethernet_listener_conversations nethernet_listener_conversations;

#define NETHERNET_LISTENER_PEER_LIMIT 64u /**< Longest network ID of a player kept. */

/** @brief Where the outcome of a join goes. */
typedef struct nethernet_listener_reply {
    nethernet_signaling_form form;                /**< Signaling form of the offer. */
    nethernet_http_exchange *exchange;            /**< Endpoint: request to answer. */
    uint64_t peer_id;                             /**< LAN: network ID of the player. */
    uint64_t connection_id;                       /**< LAN: connection ID chosen by the player. */
    nethernet_address peer_address;               /**< LAN: address of the player. */
    char peer[NETHERNET_LISTENER_PEER_LIMIT + 1]; /**< LAN and Xbox: network ID of the player as text. */
} nethernet_listener_reply;

/** @brief Offer under consideration; the pointers stay valid during the call that takes it. */
typedef struct nethernet_listener_offer {
    nethernet_listener_reply reply;   /**< Where the outcome goes. */
    const char *network_id;           /**< Network ID of the player. */
    const char *sdp;                  /**< Offer text. */
    size_t sdp_size;                  /**< Its size. */
    nethernet_address signaling_peer; /**< Address the offer came from. */
} nethernet_listener_offer;

/** @brief One worker of the listener. */
typedef struct nethernet_listener_slot {
    nethernet_listener *listener;     /**< Owner. */
    uint32_t index;                   /**< Worker index. */
    nethernet_worker *worker;         /**< Worker. */
    nethernet_session_port *port;     /**< Session port; null until opened. */
    nethernet_atomic_u32 sessions;    /**< Sessions open on this worker. */
    nethernet_status start_status;    /**< Outcome of opening the port. */
    nethernet_worker_task start_task; /**< Opens the port. */
    nethernet_worker_task stop_task;  /**< Closes the sessions and releases the port. */
} nethernet_listener_slot;

/** @brief Listener. */
struct nethernet_listener {
    nethernet_atomic_u32 references;                                      /**< Owner reference plus tasks in flight. */
    nethernet_atomic_u32 pending;                                         /**< Slots still starting or stopping. */
    nethernet_atomic_u32 sessions;                                        /**< Sessions open. */
    nethernet_atomic_u32 close_requested;                                 /**< nethernet_listener_close() was called. */
    nethernet_atomic_u64 endpoint_local;                                  /**< Packed port of the endpoint, for any
                                                                               thread. */
    nethernet_atomic_u64 lan_local;                                       /**< Port of LAN signaling, for any thread. */
    nethernet_runtime *runtime;                                           /**< Runtime. */
    const nethernet_allocator *allocator;                                 /**< Provider. */
    nethernet_listener_config config;                                     /**< Settings with pointers into this
                                                                               object. */
    nethernet_listener_events events;                                     /**< Callbacks. */
    uint32_t slot_count;                                                  /**< Workers used. */
    nethernet_listener_slot *slots;                                       /**< One per worker. */
    nethernet_session_credentials *credentials;                           /**< DTLS certificate shared by the
                                                                               sessions. */
    nethernet_signing_key identity_key;                                   /**< Host identity. */
    nethernet_jwk_set *service_keys;                                      /**< Keys given by the application, or
                                                                               null. */
    nethernet_tls_profile *service_tls;                                   /**< Client profile of the key downloads. */
    nethernet_service_key_cache *key_cache;                               /**< Downloaded keys, or null. */
    nethernet_listener_gate gate;                                         /**< Offers per second. */
    nethernet_listener_parked_join *parked;                               /**< Joins waiting for a key download. */
    uint32_t parked_count;                                                /**< Their number. */
    nethernet_listener_lan *lan;                                          /**< LAN signaling, or null. */
    nethernet_listener_xbox *xbox;                                        /**< Xbox signaling, or null. */
    nethernet_listener_conversations *conversations;                      /**< LAN and Xbox negotiations, or null. */
    uint64_t network_id;                                                  /**< Network ID announced on the LAN. */
    nethernet_tls_profile *tls;                                           /**< HTTPS profile, or null. */
    nethernet_http_server *http;                                          /**< Endpoint server on the first worker. */
    nethernet_address endpoint_address;                                   /**< Bound endpoint address. */
    bool started;                                                         /**< on_ready reported success. */
    bool closing;                                                         /**< Shutting down; joins are refused. */
    char *identity_value;                                                 /**< Cached host identity attribute. */
    size_t identity_capacity;                                             /**< Its buffer size. */
    int64_t identity_expires;                                             /**< Unix time when the cache must be
                                                                               renewed. */
    nethernet_endpoint_announcement announcement;                         /**< Served announcement. */
    nethernet_address public_addresses[NETHERNET_LISTENER_PUBLIC_LIMIT];  /**< Copies of the public addresses. */
    nethernet_ice_server_url stun_servers[NETHERNET_LISTENER_STUN_LIMIT]; /**< STUN servers of the configuration. */
    nethernet_relay_server relay_servers[NETHERNET_TURN_SERVER_LIMIT];    /**< TURN servers of the configuration. */
    nethernet_tls_profile *relay_profiles[NETHERNET_TURN_SERVER_LIMIT];   /**< Profiles of servers with own
                                                                               authorities. */
    nethernet_worker_task finish_start_task;                              /**< Opens the endpoint once every port is
                                                                               ready. */
    nethernet_worker_task close_task;                                     /**< Starts the shutdown on the first
                                                                               worker. */
    nethernet_worker_task finish_close_task;                              /**< Reports on_closed once every slot
                                                                               stopped. */
};

/**
 * @brief Gives the configured STUN and TURN servers to the port of a slot. Slot worker only.
 *
 * @param listener Listener.
 * @param slot     Slot with an open port.
 */
void nethernet_listener_servers_start_slot(nethernet_listener *listener, nethernet_listener_slot *slot);

/**
 * @brief Gives more STUN and TURN servers to the port of every slot; known servers are ignored, except that a known
 * TURN server takes the new credentials for its next allocation. Any thread.
 *
 * @param listener    Listener.
 * @param stun        STUN servers; copied.
 * @param stun_count  Number of STUN servers.
 * @param relays      TURN servers; copied.
 * @param relay_count Number of TURN servers.
 */
void nethernet_listener_servers_share(nethernet_listener *listener, const nethernet_ice_server_url *stun,
                                      size_t stun_count, const nethernet_relay_server *relays, size_t relay_count);

/** @brief Drops a reference; the last one frees the listener. Any thread. */
void nethernet_listener_release(nethernet_listener *listener);

/** @brief Handles an endpoint request on the first worker. */
void nethernet_listener_handle_request(void *context, nethernet_http_exchange *exchange,
                                       const nethernet_http_message *request);

/**
 * @brief Verifies an offer, asks the application and creates the session; first worker only.
 *
 * @param listener Listener.
 * @param offer    Offer.
 * @param may_wait Allow waiting for a download of the service keys.
 * @return Zero once the outcome is under way, or 1 when the caller must keep the offer and wait.
 */
uint16_t nethernet_listener_process_offer(nethernet_listener *listener, const nethernet_listener_offer *offer,
                                          bool may_wait);

/** @brief Returns the CONNECTERROR code for a refusal expressed as an HTTP status. */
int nethernet_listener_refusal_error(uint16_t code);

/** @brief Delivers an answer through the form of the offer; first worker only. */
void nethernet_listener_reply_answer(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                     nethernet_session *session, const char *answer, size_t answer_size,
                                     const char *candidates, size_t candidates_size);

/** @brief Delivers a refusal, as an HTTP status, through the form of the offer; first worker only. */
void nethernet_listener_reply_refusal(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                      uint16_t code);

/** @brief Opens LAN signaling; first worker only. */
nethernet_status nethernet_listener_lan_open(nethernet_listener *listener, nethernet_worker *worker);

/** @brief Closes LAN signaling and forgets its negotiations; first worker only. */
void nethernet_listener_lan_close(nethernet_listener *listener);

/** @brief Publishes the current announcement to LAN discovery; first worker only. */
void nethernet_listener_lan_announce(nethernet_listener *listener);

/** @brief Sends an answer and the host candidates to a LAN player; first worker only. */
void nethernet_listener_lan_answer(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                   nethernet_session *session, const char *answer, size_t answer_size,
                                   const char *candidates, size_t candidates_size);

/** @brief Sends CONNECTERROR for a refused LAN offer; first worker only. */
void nethernet_listener_lan_refuse(nethernet_listener *listener, const nethernet_listener_reply *reply, uint16_t code);

/** @brief Creates the table of negotiations; first worker only. */
nethernet_status nethernet_listener_conversations_open(nethernet_listener *listener, nethernet_worker *worker);

/** @brief Forgets every negotiation; first worker only. */
void nethernet_listener_conversations_close(nethernet_listener *listener);

/** @brief Returns true when a negotiation with this player and connection ID is followed. */
bool nethernet_listener_conversation_known(const nethernet_listener *listener, const char *peer,
                                           uint64_t connection_id);

/**
 * @brief Follows a negotiation whose session is being created: its candidates and errors are kept until the answer,
 * and a repeated offer is ignored. First worker only.
 *
 * @param listener      Listener.
 * @param peer          Network ID of the player.
 * @param source        Address the offer came from; an unspecified one for the Xbox form, which has none.
 * @param connection_id Connection ID of the offer.
 */
void nethernet_listener_conversation_begin(nethernet_listener *listener, const char *peer,
                                           const nethernet_address *source, uint64_t connection_id);

/**
 * @brief Forgets a negotiation whose session could not be created, with the signals kept for it. First worker only.
 *
 * @param listener      Listener.
 * @param peer          Network ID of the player.
 * @param connection_id Connection ID of the offer.
 */
void nethernet_listener_conversation_end(nethernet_listener *listener, const char *peer, uint64_t connection_id);

/**
 * @brief Follows a negotiation for later candidates and errors and passes on those that arrived while its session
 * was being created; holds a reference to the session. First worker only.
 *
 * @param listener      Listener.
 * @param peer          Network ID of the player.
 * @param source        Address the offer came from; an unspecified one for the Xbox form, which has none.
 * @param connection_id Connection ID of the offer.
 * @param session       Session of the answer.
 */
void nethernet_listener_conversation_add(nethernet_listener *listener, const char *peer,
                                         const nethernet_address *source, uint64_t connection_id,
                                         nethernet_session *session);

/**
 * @brief Passes a CANDIDATEADD or CONNECTERROR to the session of its negotiation, or keeps it while the session is
 * being created; others are ignored, and so is a signal from another IP address than the offer: the network and
 * connection IDs are visible to the whole LAN.
 *
 * @param listener Listener.
 * @param peer     Network ID of the sender.
 * @param source   Address the signal came from; an unspecified one for the Xbox form.
 * @param signal   Signal.
 */
void nethernet_listener_conversation_forward(nethernet_listener *listener, const char *peer,
                                             const nethernet_address *source,
                                             const nethernet_negotiation_signal *signal);

/** @brief Opens Xbox signaling for the listener network ID; first worker only. */
nethernet_status nethernet_listener_xbox_open(nethernet_listener *listener);

/** @brief Closes Xbox signaling and session publishing; first worker only. */
void nethernet_listener_xbox_close(nethernet_listener *listener);

/** @brief Publishes the current announcement to the Xbox Live session; first worker only. */
void nethernet_listener_xbox_announce(nethernet_listener *listener);

/** @brief Sends an answer and the host candidates through Xbox signaling; first worker only. */
void nethernet_listener_xbox_answer(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                    nethernet_session *session, const char *answer, size_t answer_size,
                                    const char *candidates, size_t candidates_size);

/** @brief Sends CONNECTERROR through Xbox signaling; first worker only. */
void nethernet_listener_xbox_refuse(nethernet_listener *listener, const nethernet_listener_reply *reply, uint16_t code);

/** @brief Handles again the joins that waited for a key download; first worker only. */
void nethernet_listener_resume_parked(void *context);

/** @brief Answers every waiting join with 503; first worker only. */
void nethernet_listener_refuse_parked(nethernet_listener *listener);

/** @brief Starts the shutdown from the first worker. */
void nethernet_listener_begin_close(nethernet_listener *listener);

/** @brief Posts the start tasks of every slot. */
void nethernet_listener_begin_start(nethernet_listener *listener);

#endif /* NETHERNET_API_LISTENER_LISTENER_RECORD_H */
