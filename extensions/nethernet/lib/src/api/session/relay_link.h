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
 * @file relay_link.h
 * @brief TURN allocation of a session port: server rotation, name resolution, timers and credential updates around
 * the sans-IO TURN client.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_SESSION_RELAY_LINK_H
#define NETHERNET_API_SESSION_RELAY_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "core/timing/timer.h"
#include "platform/net/byte_stream/byte_stream.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/worker.h"
#include "security/dtls/dtls_transport.h"
#include "security/tls/tls_profile.h"
#include "transport/turn/relay_server.h"
#include "transport/turn/turn_client.h"
#include "transport/turn/turn_stream_framer.h"

/** @brief Most TURN servers known per link; further servers are refused. */
#define NETHERNET_RELAY_SERVER_LIMIT 4u

/** @brief First wait after a server failed; it doubles up to NETHERNET_RELAY_RETRY_MAX_MS. */
#define NETHERNET_RELAY_RETRY_MIN_MS 5000u

/** @brief Longest wait between allocation attempts. */
#define NETHERNET_RELAY_RETRY_MAX_MS 300000u

/** @brief Longest wait for the TCP connection and TLS handshake of a server reached over a stream. */
#define NETHERNET_RELAY_CONNECT_TIMEOUT_MS 10000u

/** @brief Callbacks of a link; they run on its worker. */
typedef struct nethernet_relay_link_callbacks {
    /**
     * @brief Transmits a datagram to a server reached over UDP from the session socket.
     *
     * @param context Value of this structure.
     * @param server  Server address.
     * @param data    Bytes, valid during the call.
     * @param size    Size.
     */
    void (*send)(void *context, const nethernet_address *server, const uint8_t *data, size_t size);

    /**
     * @brief The relayed address appeared, changed or went away.
     *
     * @param context Value of this structure.
     */
    void (*on_change)(void *context);

    /**
     * @brief A peer sent a datagram through the relay.
     *
     * @param context Value of this structure.
     * @param peer    Peer address.
     * @param data    Datagram, valid during the call.
     * @param size    Size.
     */
    void (*on_data)(void *context, const nethernet_address *peer, const uint8_t *data, size_t size);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_relay_link_callbacks;

/** @brief Connection of a link to a server reached over TCP or TLS. */
typedef struct nethernet_relay_link_connection {
    nethernet_byte_stream stream;        /**< Stream to the server. */
    bool open;                           /**< @ref stream is open or connecting. */
    bool connecting;                     /**< The connection is not established yet. */
    nethernet_turn_stream_framer framer; /**< Splits the stream into messages. */
    nethernet_tls_profile *system_tls;   /**< Profile for TLS servers without their own authorities. */
    nethernet_dtls_transport *dtls;      /**< DTLS towards a "turns:" server over UDP, or null. */
    bool dtls_failed;                    /**< @ref dtls failed or closed; the timer drops it. */
    uint64_t connect_deadline_ms;        /**< When a DTLS handshake still in progress is abandoned. */
    nethernet_tls_profile *system_dtls;  /**< Profile for DTLS servers without their own authorities. */
} nethernet_relay_link_connection;

/** @brief Link embedded in the session port. Worker thread only. */
typedef struct nethernet_relay_link {
    nethernet_worker *worker;                                     /**< Worker of the socket. */
    const nethernet_allocator *allocator;                         /**< Provider of the client. */
    nethernet_address_family family;                              /**< Family of the socket. */
    nethernet_relay_link_callbacks callbacks;                     /**< Callbacks. */
    nethernet_name_resolver *resolver;                            /**< Resolver of the host names. */
    nethernet_relay_server servers[NETHERNET_RELAY_SERVER_LIMIT]; /**< Known servers. */
    size_t server_count;                                          /**< Servers in use. */
    size_t active;                                                /**< Server tried or used now. */
    nethernet_name_lookup *lookup;                                /**< Lookup in flight, or null. */
    nethernet_address server_address;                             /**< Resolved address of the active server. */
    nethernet_turn_client *client;                                /**< Allocation, or null between attempts. */
    nethernet_relay_link_connection connection;                   /**< Connection to a TCP or TLS server. */
    bool failed;                                                  /**< The client failed and is released at the next
                                                                       timer. */
    bool ready;                                                   /**< The relayed address is usable. */
    bool stopped;                                                 /**< nethernet_relay_link_stop() ran. */
    uint32_t retry_ms;                                            /**< Wait before the next attempt. */
    size_t round_failures;                                        /**< Servers that failed since the last wait. */
    nethernet_timer timer;                                        /**< Client deadline or next attempt. */
} nethernet_relay_link;

/**
 * @brief Prepares an idle link.
 *
 * @param link      Link.
 * @param worker    Worker of the socket.
 * @param allocator Provider; must outlive the link.
 * @param family    Family of the socket; IPv6 sockets also reach IPv4 servers.
 * @param callbacks Callbacks; copied.
 */
void nethernet_relay_link_init(nethernet_relay_link *link, nethernet_worker *worker,
                               const nethernet_allocator *allocator, nethernet_address_family family,
                               const nethernet_relay_link_callbacks *callbacks);

/**
 * @brief Adds a server, or replaces the credentials of a known one for its next allocation, and starts allocating
 * when the link is idle.
 *
 * @param link     Link.
 * @param resolver Resolver of host names; must outlive the link.
 * @param server   Server; copied.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_LIMIT_REACHED.
 */
nethernet_status nethernet_relay_link_add_server(nethernet_relay_link *link, nethernet_name_resolver *resolver,
                                                 const nethernet_relay_server *server);

/**
 * @brief Offers a datagram received by the socket.
 *
 * @param link   Link.
 * @param source Sender address.
 * @param data   Datagram.
 * @param size   Size.
 * @return True when it came from the active server and was consumed.
 */
bool nethernet_relay_link_receive(nethernet_relay_link *link, const nethernet_address *source, const uint8_t *data,
                                  size_t size);

/**
 * @brief Relays a datagram to a peer.
 *
 * @param link Link.
 * @param peer Peer address.
 * @param data Datagram.
 * @param size Size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE when not ready, or the statuses of
 *         nethernet_turn_client_send().
 */
nethernet_status nethernet_relay_link_send(nethernet_relay_link *link, const nethernet_address *peer,
                                           const uint8_t *data, size_t size);

/**
 * @brief Returns the relayed address.
 *
 * @param link Link.
 * @return Address, or null unless an allocation is ready.
 */
const nethernet_address *nethernet_relay_link_relayed(const nethernet_relay_link *link);

/**
 * @brief Releases the allocation at the server and stops; the link can be discarded afterwards.
 *
 * @param link Link.
 */
void nethernet_relay_link_stop(nethernet_relay_link *link);

#endif /* NETHERNET_API_SESSION_RELAY_LINK_H */
