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
 * @file session_port.h
 * @brief UDP port of one worker shared by many sessions, with routing of datagrams to their sessions.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_SESSION_SESSION_PORT_H
#define NETHERNET_API_SESSION_SESSION_PORT_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "core/memory/route_table.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/worker_task.h"
#include "transport/ice/ice_candidate.h"
#include "transport/ice/ice_path.h"
#include "transport/ice/ice_server_url.h"
#include "transport/turn/relay_server.h"

/** @brief Opaque port. */
typedef struct nethernet_session_port nethernet_session_port;

#define NETHERNET_SESSION_PORT_ADDRESS_SLOTS   8u /**< Remote addresses remembered per endpoint. */
#define NETHERNET_SESSION_PORT_CANDIDATE_LIMIT 8u /**< Local candidates of a port. */
#define NETHERNET_SESSION_PORT_BASE_LIMIT      6u /**< Host and advertised candidates; the rest are discovered. */

/**
 * @brief Receives a datagram routed to an endpoint.
 *
 * @param context Value given to nethernet_session_port_attach().
 * @param path    NETHERNET_ICE_PATH_RELAY when the datagram came through the relay.
 * @param source  Sender address.
 * @param data    Datagram, valid during the call.
 * @param size    Datagram size.
 */
typedef void (*nethernet_session_port_handler)(void *context, nethernet_ice_path path, const nethernet_address *source,
                                               const uint8_t *data, size_t size);

/** @brief Routing entries of one session, embedded in it. */
typedef struct nethernet_session_port_endpoint {
    nethernet_route_node ufrag_node;                                          /**< Local ICE username fragment. */
    nethernet_route_node address_nodes[NETHERNET_SESSION_PORT_ADDRESS_SLOTS]; /**< Remote addresses seen or used. */
    size_t next_slot;                                                         /**< Slot replaced next. */
    struct nethernet_session_port_endpoint *previous;                         /**< Previous attached endpoint. */
    struct nethernet_session_port_endpoint *next;                             /**< Next attached endpoint. */
    nethernet_session_port_handler handler;                                   /**< Datagram consumer. */
    void *context;                                                            /**< Argument of @c handler. */
} nethernet_session_port_endpoint;

/**
 * @brief Opens a port on a worker; the caller holds one reference. Worker thread only.
 *
 * Host candidates are the bound address, or every usable interface address when bound to an unspecified
 * address. Advertised addresses become server-reflexive candidates with the bound port when theirs is zero.
 *
 * @param worker           Worker that owns the port.
 * @param allocator        Provider; must outlive the port.
 * @param bind_address     Local address and port; port zero picks one.
 * @param advertised       Public addresses announced as candidates, or null.
 * @param advertised_count Number of advertised addresses.
 * @param out_port         Receives the port, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_ADDRESS_IN_USE,
 *         NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_session_port_open(nethernet_worker *worker, const nethernet_allocator *allocator,
                                             const nethernet_address *bind_address, const nethernet_address *advertised,
                                             size_t advertised_count, nethernet_session_port **out_port);

/** @brief Adds a reference. Worker thread only. */
void nethernet_session_port_retain(nethernet_session_port *port);

/** @brief Drops a reference; the socket closes with the last one. Worker thread only; null is ignored. */
void nethernet_session_port_release(nethernet_session_port *port);

/**
 * @brief Routes STUN requests carrying @p ufrag to an endpoint and retains the port.
 *
 * @param port     Port.
 * @param endpoint Endpoint embedded in a session; must stay valid until detached.
 * @param ufrag    Local ICE username fragment.
 * @param handler  Datagram consumer.
 * @param context  Argument of @p handler.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_session_port_attach(nethernet_session_port *port, nethernet_session_port_endpoint *endpoint,
                                               const char *ufrag, nethernet_session_port_handler handler,
                                               void *context);

/** @brief Removes every route of an endpoint and releases the port. */
void nethernet_session_port_detach(nethernet_session_port *port, nethernet_session_port_endpoint *endpoint);

/**
 * @brief Sends a datagram directly or through the relay and routes later datagrams from @p destination to the
 * endpoint.
 *
 * A destination that already belongs to another endpoint keeps its route, unless the datagram answers a STUN request
 * that the endpoint is handling: signaled addresses are not verified, an answered request is.
 *
 * @param port        Port.
 * @param endpoint    Attached endpoint.
 * @param path        Path of the datagram.
 * @param destination Remote address.
 * @param data        Datagram.
 * @param size        Datagram size.
 * @return The statuses of nethernet_udp_socket_send() or nethernet_relay_link_send().
 */
nethernet_status nethernet_session_port_send(nethernet_session_port *port, nethernet_session_port_endpoint *endpoint,
                                             nethernet_ice_path path, const nethernet_address *destination,
                                             const void *data, size_t size);

/**
 * @brief Copies the local candidates: host and advertised ones, then the discovered server-reflexive one and the
 * relayed one when they exist.
 *
 * @param port     Port.
 * @param out      Destination.
 * @param capacity Entries available.
 * @return Entries written.
 */
size_t nethernet_session_port_candidates(const nethernet_session_port *port, nethernet_ice_candidate *out,
                                         size_t capacity);

/** @brief Returns the priority of the first host candidate, used for peer-reflexive candidates. */
uint32_t nethernet_session_port_host_priority(const nethernet_session_port *port);

/** @brief Returns the worker of the port. */
nethernet_worker *nethernet_session_port_worker(const nethernet_session_port *port);

/** @brief Returns the bound address with its actual port. */
const nethernet_address *nethernet_session_port_local_address(const nethernet_session_port *port);

/**
 * @brief Calls @p visit for every attached endpoint; the visit may detach the endpoint it receives.
 *
 * @param port    Port.
 * @param visit   Called with the context given at attachment.
 * @param context Extra argument of @p visit.
 */
void nethernet_session_port_for_each(nethernet_session_port *port, void (*visit)(void *endpoint_context, void *context),
                                     void *context);

/**
 * @brief Asks a STUN server for the public address of the port; the answer becomes a server-reflexive candidate
 * unless it equals a host candidate, and is refreshed while the port lives. A server already asked is ignored.
 *
 * @param port     Port.
 * @param resolver Resolver of the host name; must outlive the port.
 * @param server   Server; copied.
 * @return The statuses of nethernet_reflexive_probe_add().
 */
nethernet_status nethernet_session_port_add_stun_server(nethernet_session_port *port, nethernet_name_resolver *resolver,
                                                        const nethernet_ice_server_url *server);

/**
 * @brief Registers the receiver of candidate changes (reflexive or relayed); one per port, null removes it.
 *
 * @param port      Port.
 * @param on_change Called after the candidates changed.
 * @param context   Argument of @p on_change.
 */
void nethernet_session_port_watch_candidates(nethernet_session_port *port, void (*on_change)(void *context),
                                             void *context);

/**
 * @brief Adds a TURN server whose allocation provides a relayed candidate, or updates the credentials of a known one.
 *
 * @param port     Port.
 * @param resolver Resolver of the host name; must outlive the port.
 * @param server   Server and credentials; copied.
 * @return The statuses of nethernet_relay_link_add_server().
 */
nethernet_status nethernet_session_port_add_relay_server(nethernet_session_port *port,
                                                         nethernet_name_resolver *resolver,
                                                         const nethernet_relay_server *server);

/**
 * @brief Reads the relayed candidate.
 *
 * @param port Port.
 * @param out  Receives the candidate.
 * @return False while no allocation is ready.
 */
bool nethernet_session_port_relayed_candidate(const nethernet_session_port *port, nethernet_ice_candidate *out);

/** @brief Returns the number of attached endpoints. */
size_t nethernet_session_port_endpoint_count(const nethernet_session_port *port);

#endif /* NETHERNET_API_SESSION_SESSION_PORT_H */
