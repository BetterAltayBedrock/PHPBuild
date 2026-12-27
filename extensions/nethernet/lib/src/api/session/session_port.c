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
 * @file session_port.c
 * @brief UDP port of one worker shared by many sessions.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "api/session/session_port.h"

#include <stdint.h>
#include <string.h>

#include "api/session/reflexive_probe.h"
#include "api/session/relay_link.h"
#include "core/address/address_compare.h"
#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "platform/net/interface_addresses/interface_addresses.h"
#include "platform/net/udp_socket/udp_socket.h"
#include "platform/runtime/worker.h"
#include "transport/ice/stun_binding.h"
#include "transport/ice/stun_constants.h"
#include "transport/ice/stun_message.h"

enum { address_key_size = 23 };

struct nethernet_session_port {
    nethernet_worker *worker;
    const nethernet_allocator *allocator;
    nethernet_udp_socket *socket;
    nethernet_address local;
    uint32_t references;
    size_t endpoint_count;
    nethernet_session_port_endpoint *endpoints;
    nethernet_route_table ufrags;
    nethernet_route_table addresses;
    const nethernet_session_port_endpoint *requested; /**< Endpoint handling a STUN request, or null. */
    nethernet_address requester;                      /**< Source of that request. */
    size_t candidate_count;
    nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
    bool has_discovered;
    nethernet_ice_candidate discovered;
    nethernet_reflexive_probe probe;
    nethernet_relay_link relay;
    void (*on_change)(void *context);
    void *change_context;
};

static void port_address_key(const nethernet_address *address, uint8_t key[address_key_size])
{
    key[0] = (uint8_t)address->family;
    key[1] = (uint8_t)(address->port >> 8);
    key[2] = (uint8_t)address->port;
    key[3] = (uint8_t)(address->scope_id >> 24);
    key[4] = (uint8_t)(address->scope_id >> 16);
    key[5] = (uint8_t)(address->scope_id >> 8);
    key[6] = (uint8_t)address->scope_id;
    memset(key + 7, 0, 16);
    memcpy(key + 7, address->ip, address->family == NETHERNET_ADDRESS_IPV4 ? 4 : 16);
}

/* Routes an address to an endpoint. One that belongs to another endpoint moves only with proof that its owner speaks
 * to the new one: the addresses a peer signals are only claims, and may be those of somebody else. */
static void port_learn(nethernet_session_port *port, nethernet_session_port_endpoint *endpoint,
                       const nethernet_address *remote, const bool proven)
{
    uint8_t key[address_key_size];
    port_address_key(remote, key);

    for (size_t index = 0; index < NETHERNET_SESSION_PORT_ADDRESS_SLOTS; ++index) {
        const nethernet_route_node *node = &endpoint->address_nodes[index];

        if (node->inserted && node->key_size == address_key_size && memcmp(node->key, key, address_key_size) == 0) {
            return;
        }
    }

    if (!proven && nethernet_route_table_find(&port->addresses, key, sizeof(key)) != NULL) {
        return;
    }

    nethernet_route_node *node = &endpoint->address_nodes[endpoint->next_slot];
    endpoint->next_slot = (endpoint->next_slot + 1) % NETHERNET_SESSION_PORT_ADDRESS_SLOTS;
    nethernet_route_table_remove(&port->addresses, node);
    nethernet_route_node_set(node, key, sizeof(key), endpoint);
    nethernet_route_table_insert(&port->addresses, node);
}

/* An endpoint answers a request only after checking its MESSAGE-INTEGRITY, so an answer sent to the source of the
 * request being handled proves that the source knows the password of the session. */
static bool port_proven(const nethernet_session_port *port, const nethernet_session_port_endpoint *endpoint,
                        const nethernet_address *destination, const uint8_t *data, const size_t size)
{
    return port->requested == endpoint && nethernet_stun_binding_is_response(data, size) &&
           nethernet_address_equal(&port->requester, destination);
}

static nethernet_session_port_endpoint *port_find_by_ufrag(const nethernet_session_port *port, const uint8_t *data,
                                                           const size_t size)
{
    nethernet_stun_message message;
    const uint8_t *username = NULL;
    size_t username_size = 0;

    if (nethernet_stun_message_parse(data, size, &message) != NETHERNET_STATUS_OK ||
        !nethernet_stun_message_find(&message, NETHERNET_STUN_ATTRIBUTE_USERNAME, &username, &username_size)) {
        return NULL;
    }

    size_t ufrag_size = 0;

    while (ufrag_size < username_size && username[ufrag_size] != ':') {
        ++ufrag_size;
    }

    return nethernet_route_table_find(&port->ufrags, username, ufrag_size);
}

static void port_route(nethernet_session_port *port, const nethernet_ice_path path, const nethernet_address *source,
                       const uint8_t *data, const size_t size)
{
    if (size >= NETHERNET_STUN_HEADER_SIZE && data[0] <= 1) {
        const nethernet_session_port_endpoint *requested = port_find_by_ufrag(port, data, size);

        if (requested != NULL) {
            nethernet_session_port_retain(port);
            port->requested = requested;
            port->requester = *source;
            requested->handler(requested->context, path, source, data, size);
            port->requested = NULL;
            nethernet_session_port_release(port);

            return;
        }
    }

    uint8_t key[address_key_size];
    port_address_key(source, key);
    const nethernet_session_port_endpoint *endpoint = nethernet_route_table_find(&port->addresses, key, sizeof(key));

    if (endpoint != NULL) {
        endpoint->handler(endpoint->context, path, source, data, size);
    }
}

static void port_receive(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    nethernet_session_port *port = context;

    if (nethernet_relay_link_receive(&port->relay, source, data, size) ||
        nethernet_reflexive_probe_receive(&port->probe, source, data, size)) {
        return;
    }

    port_route(port, NETHERNET_ICE_PATH_DIRECT, source, data, size);
}

static void port_add_candidate(nethernet_session_port *port, const nethernet_ice_candidate_type type,
                               const nethernet_address *address)
{
    if (port->candidate_count == NETHERNET_SESSION_PORT_BASE_LIMIT) {
        return;
    }

    nethernet_ice_candidate *candidate = &port->candidates[port->candidate_count];
    candidate->type = type;
    candidate->address = *address;
    candidate->address.port = address->port != 0 ? address->port : port->local.port;
    candidate->priority = nethernet_ice_candidate_priority(type, (uint16_t)(65535u - port->candidate_count));
    ++port->candidate_count;
}

static void port_probe_send(void *context, const nethernet_address *destination, const uint8_t *data, const size_t size)
{
    const nethernet_session_port *port = context;
    (void)nethernet_udp_socket_send(port->socket, destination, data, size);
}

static void port_notify(nethernet_session_port *port)
{
    if (port->on_change != NULL) {
        port->on_change(port->change_context);
    }
}

/* The discovered address replaces the previous one; an address already announced adds nothing. */
static void port_probe_mapped(void *context, const nethernet_address *mapped)
{
    nethernet_session_port *port = context;

    for (size_t index = 0; index < port->candidate_count; ++index) {
        if (nethernet_address_same_endpoint(&port->candidates[index].address, mapped)) {
            return;
        }
    }

    port->discovered.type = NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE;
    port->discovered.address = *mapped;
    port->discovered.priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE, 65535u);
    port->has_discovered = true;
    port_notify(port);
}

static void port_relay_send(void *context, const nethernet_address *server, const uint8_t *data, const size_t size)
{
    const nethernet_session_port *port = context;
    (void)nethernet_udp_socket_send(port->socket, server, data, size);
}

static void port_relay_change(void *context)
{
    port_notify(context);
}

static void port_relay_data(void *context, const nethernet_address *peer, const uint8_t *data, const size_t size)
{
    port_route(context, NETHERNET_ICE_PATH_RELAY, peer, data, size);
}

static bool port_unspecified(const nethernet_address *address)
{
    for (size_t index = 0; index < 16; ++index) {
        if (address->ip[index] != 0) {
            return false;
        }
    }

    return true;
}

static void port_collect_candidates(nethernet_session_port *port, const nethernet_address *advertised,
                                    const size_t advertised_count)
{
    if (!port_unspecified(&port->local)) {
        port_add_candidate(port, NETHERNET_ICE_CANDIDATE_HOST, &port->local);
    } else {
        nethernet_address interfaces[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
        size_t count = 0;
        const nethernet_address_family family =
            port->local.family == NETHERNET_ADDRESS_IPV4 ? NETHERNET_ADDRESS_IPV4 : NETHERNET_ADDRESS_UNSPECIFIED;
        nethernet_interface_addresses_list(family, interfaces, NETHERNET_SESSION_PORT_BASE_LIMIT - advertised_count,
                                           &count);

        for (size_t index = 0; index < count; ++index) {
            port_add_candidate(port, NETHERNET_ICE_CANDIDATE_HOST, &interfaces[index]);
        }

        if (count == 0) {
            const nethernet_address loopback = {
                .family = NETHERNET_ADDRESS_IPV4,
                .port = port->local.port,
                .scope_id = 0,
                .ip = {127, 0, 0, 1},
            };
            port_add_candidate(port, NETHERNET_ICE_CANDIDATE_HOST, &loopback);
        }
    }

    for (size_t index = 0; index < advertised_count; ++index) {
        port_add_candidate(port, NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE, &advertised[index]);
    }
}

nethernet_status nethernet_session_port_open(nethernet_worker *worker, const nethernet_allocator *allocator,
                                             const nethernet_address *bind_address, const nethernet_address *advertised,
                                             const size_t advertised_count, nethernet_session_port **out_port)
{
    *out_port = NULL;

    if (bind_address == NULL || (advertised == NULL && advertised_count > 0) ||
        advertised_count >= NETHERNET_SESSION_PORT_BASE_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_session_port *port = nethernet_allocate_zeroed(allocator, sizeof(*port),
                                                             _Alignof(nethernet_session_port));

    if (port == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    port->worker = worker;
    port->allocator = allocator;
    port->references = 1;
    nethernet_route_table_init(&port->ufrags, allocator);
    nethernet_route_table_init(&port->addresses, allocator);
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    nethernet_status status = nethernet_udp_socket_open(nethernet_worker_loop(worker), bind_address, &options,
                                                        port_receive, port, &port->socket);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_udp_socket_local_address(port->socket, &port->local);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_udp_socket_close(port->socket);
        nethernet_release(allocator, port, sizeof(*port));

        return status;
    }

    port_collect_candidates(port, advertised, advertised_count);
    const nethernet_reflexive_probe_callbacks probe_callbacks = {
        .send = port_probe_send,
        .on_mapped = port_probe_mapped,
        .context = port,
    };
    nethernet_reflexive_probe_init(&port->probe, worker, port->local.family, &probe_callbacks);
    const nethernet_relay_link_callbacks relay_callbacks = {
        .send = port_relay_send,
        .on_change = port_relay_change,
        .on_data = port_relay_data,
        .context = port,
    };
    nethernet_relay_link_init(&port->relay, worker, allocator, port->local.family, &relay_callbacks);
    *out_port = port;

    return NETHERNET_STATUS_OK;
}

void nethernet_session_port_retain(nethernet_session_port *port)
{
    ++port->references;
}

void nethernet_session_port_release(nethernet_session_port *port)
{
    if (port == NULL) {
        return;
    }

    --port->references;

    if (port->references > 0) {
        return;
    }

    nethernet_reflexive_probe_stop(&port->probe);
    nethernet_relay_link_stop(&port->relay);
    nethernet_udp_socket_close(port->socket);
    nethernet_route_table_release(&port->ufrags);
    nethernet_route_table_release(&port->addresses);
    nethernet_release(port->allocator, port, sizeof(*port));
}

nethernet_status nethernet_session_port_attach(nethernet_session_port *port, nethernet_session_port_endpoint *endpoint,
                                               const char *ufrag, const nethernet_session_port_handler handler,
                                               void *context)
{
    memset(endpoint, 0, sizeof(*endpoint));
    endpoint->handler = handler;
    endpoint->context = context;

    if (!nethernet_route_node_set(&endpoint->ufrag_node, ufrag, nethernet_bounded_length(ufrag, NETHERNET_TEXT_LIMIT),
                                  endpoint)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const nethernet_status status = nethernet_route_table_insert(&port->ufrags, &endpoint->ufrag_node);

    if (status == NETHERNET_STATUS_OK) {
        ++port->endpoint_count;
        endpoint->next = port->endpoints;

        if (port->endpoints != NULL) {
            port->endpoints->previous = endpoint;
        }

        port->endpoints = endpoint;
        nethernet_session_port_retain(port);
    }

    return status;
}

void nethernet_session_port_detach(nethernet_session_port *port, nethernet_session_port_endpoint *endpoint)
{
    nethernet_route_table_remove(&port->ufrags, &endpoint->ufrag_node);

    for (size_t index = 0; index < NETHERNET_SESSION_PORT_ADDRESS_SLOTS; ++index) {
        nethernet_route_table_remove(&port->addresses, &endpoint->address_nodes[index]);
    }

    if (endpoint->previous != NULL) {
        endpoint->previous->next = endpoint->next;
    } else {
        port->endpoints = endpoint->next;
    }

    if (endpoint->next != NULL) {
        endpoint->next->previous = endpoint->previous;
    }

    endpoint->previous = NULL;
    endpoint->next = NULL;
    --port->endpoint_count;
    nethernet_session_port_release(port);
}

void nethernet_session_port_for_each(nethernet_session_port *port, void (*visit)(void *endpoint_context, void *context),
                                     void *context)
{
    nethernet_session_port_retain(port);
    const nethernet_session_port_endpoint *endpoint = port->endpoints;

    while (endpoint != NULL) {
        const nethernet_session_port_endpoint *next = endpoint->next;
        visit(endpoint->context, context);
        endpoint = next;
    }

    nethernet_session_port_release(port);
}

nethernet_status nethernet_session_port_send(nethernet_session_port *port, nethernet_session_port_endpoint *endpoint,
                                             const nethernet_ice_path path, const nethernet_address *destination,
                                             const void *data, const size_t size)
{
    port_learn(port, endpoint, destination, port_proven(port, endpoint, destination, data, size));

    if (path == NETHERNET_ICE_PATH_RELAY) {
        return nethernet_relay_link_send(&port->relay, destination, data, size);
    }

    return nethernet_udp_socket_send(port->socket, destination, data, size);
}

size_t nethernet_session_port_candidates(const nethernet_session_port *port, nethernet_ice_candidate *out,
                                         const size_t capacity)
{
    size_t count = port->candidate_count < capacity ? port->candidate_count : capacity;
    memcpy(out, port->candidates, count * sizeof(nethernet_ice_candidate));

    if (port->has_discovered && count < capacity) {
        out[count++] = port->discovered;
    }

    nethernet_ice_candidate relayed;

    if (count < capacity && nethernet_session_port_relayed_candidate(port, &relayed)) {
        out[count++] = relayed;
    }

    return count;
}

bool nethernet_session_port_relayed_candidate(const nethernet_session_port *port, nethernet_ice_candidate *out)
{
    const nethernet_address *relayed = nethernet_relay_link_relayed(&port->relay);

    if (relayed == NULL) {
        return false;
    }

    out->type = NETHERNET_ICE_CANDIDATE_RELAYED;
    out->address = *relayed;
    out->priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_RELAYED, 65535u);

    return true;
}

nethernet_status nethernet_session_port_add_relay_server(nethernet_session_port *port,
                                                         nethernet_name_resolver *resolver,
                                                         const nethernet_relay_server *server)
{
    return nethernet_relay_link_add_server(&port->relay, resolver, server);
}

uint32_t nethernet_session_port_host_priority(const nethernet_session_port *port)
{
    return port->candidates[0].priority;
}

nethernet_worker *nethernet_session_port_worker(const nethernet_session_port *port)
{
    return port->worker;
}

const nethernet_address *nethernet_session_port_local_address(const nethernet_session_port *port)
{
    return &port->local;
}

nethernet_status nethernet_session_port_add_stun_server(nethernet_session_port *port, nethernet_name_resolver *resolver,
                                                        const nethernet_ice_server_url *server)
{
    return nethernet_reflexive_probe_add(&port->probe, resolver, server);
}

void nethernet_session_port_watch_candidates(nethernet_session_port *port, void (*on_change)(void *context),
                                             void *context)
{
    port->on_change = on_change;
    port->change_context = context;
}

size_t nethernet_session_port_endpoint_count(const nethernet_session_port *port)
{
    return port->endpoint_count;
}
