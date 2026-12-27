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
 * @file lan_signaling.c
 * @brief LAN signaling socket: answers discovery, learns peer addresses and carries negotiation signals.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/lan/lan_signaling.h"

#include <string.h>

#include "core/log/log_categories.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "platform/net/interface_addresses/interface_addresses.h"
#include "platform/net/udp_socket/udp_socket.h"
#include "signaling/lan/lan_cipher.h"
#include "signaling/lan/lan_packet.h"
#include "signaling/lan/lan_route.h"

#define SIGNALING_VALUE_PING      "Ping"
#define SIGNALING_VALUE_KEEPALIVE "keepalive"

/* Listing the interfaces is a slow system call, so the list is kept for a while. */
#define SIGNALING_HOST_LIST_LIFETIME_MS 5000u
#define SIGNALING_SECOND_MS             1000u

enum { lan_buffer_size = NETHERNET_UDP_RECEIVE_CAPACITY_LIMIT + 1, lan_host_address_limit = 16 };

typedef struct lan_peer {
    uint64_t network_id;
    nethernet_address address;
    uint64_t seen_ms;
} lan_peer;

struct nethernet_lan_signaling {
    const nethernet_allocator *allocator;
    nethernet_worker *worker;
    nethernet_udp_socket *socket;
    nethernet_lan_cipher cipher;
    nethernet_lan_signaling_events events;
    void *context;
    uint64_t network_id;
    nethernet_address local;
    nethernet_address host_addresses[lan_host_address_limit];
    size_t host_count;
    uint64_t host_listed_ms; /* Zero until the interfaces were listed. */
    uint64_t replies_since_ms;
    uint32_t replies;
    size_t peer_count;
    size_t server_data_size;
    uint8_t server_data[NETHERNET_LAN_SERVER_DATA_LIMIT];
    lan_peer peers[NETHERNET_LAN_PEER_LIMIT];
    uint8_t plain[lan_buffer_size];
    uint8_t scratch[lan_buffer_size / 2];
    char text[lan_buffer_size / 2];
    uint8_t sealed[lan_buffer_size + NETHERNET_LAN_MAC_SIZE + NETHERNET_LAN_BLOCK_SIZE];
};

static lan_peer *lan_find_peer(nethernet_lan_signaling *signaling, const uint64_t network_id)
{
    for (size_t index = 0; index < signaling->peer_count; ++index) {
        if (signaling->peers[index].network_id == network_id) {
            return &signaling->peers[index];
        }
    }

    return NULL;
}

/* A full table gives the slot of the peer heard from longest ago. */
static void lan_learn_peer(nethernet_lan_signaling *signaling, const uint64_t network_id,
                           const nethernet_address *address)
{
    lan_peer *peer = lan_find_peer(signaling, network_id);

    if (peer == NULL && signaling->peer_count < NETHERNET_LAN_PEER_LIMIT) {
        peer = &signaling->peers[signaling->peer_count++];
    }

    if (peer == NULL) {
        peer = &signaling->peers[0];

        for (size_t index = 1; index < signaling->peer_count; ++index) {
            if (signaling->peers[index].seen_ms < peer->seen_ms) {
                peer = &signaling->peers[index];
            }
        }
    }

    peer->network_id = network_id;
    peer->address = *address;
    peer->seen_ms = nethernet_worker_now_ms(signaling->worker);
}

/* Returns the category when trace records are wanted, with the peer address already formatted into @p text. */
static nethernet_log_category *lan_tracer(const nethernet_lan_signaling *signaling, const nethernet_address *peer,
                                          char text[NETHERNET_ADDRESS_TEXT_CAPACITY])
{
    nethernet_log_category *const category = nethernet_worker_log_category(signaling->worker, NETHERNET_LOG_LAN);

    if (!nethernet_log_enabled(category, NETHERNET_LOG_LEVEL_TRACE)) {
        return NULL;
    }

    (void)nethernet_address_format(peer, text, NETHERNET_ADDRESS_TEXT_CAPACITY);

    return category;
}

static void lan_refresh_host_addresses(nethernet_lan_signaling *signaling)
{
    const uint64_t now_ms = nethernet_worker_now_ms(signaling->worker);

    if (signaling->host_listed_ms != 0 && now_ms - signaling->host_listed_ms < SIGNALING_HOST_LIST_LIFETIME_MS) {
        return;
    }

    signaling->host_count = 0;
    signaling->host_listed_ms = now_ms;
    (void)nethernet_interface_addresses_list(NETHERNET_ADDRESS_IPV4, signaling->host_addresses, lan_host_address_limit,
                                             &signaling->host_count);
}

/* Counts one discovery reply; false when this second had its share. */
static bool lan_may_reply(nethernet_lan_signaling *signaling)
{
    const uint64_t now_ms = nethernet_worker_now_ms(signaling->worker);

    if (now_ms - signaling->replies_since_ms >= SIGNALING_SECOND_MS) {
        signaling->replies_since_ms = now_ms;
        signaling->replies = 0;
    }

    if (signaling->replies == NETHERNET_LAN_DISCOVERY_REPLIES_PER_SECOND) {
        return false;
    }

    ++signaling->replies;

    return true;
}

static nethernet_status lan_transmit(nethernet_lan_signaling *signaling, const nethernet_address *destination,
                                     const nethernet_lan_packet *packet)
{
    size_t plain_size = 0;
    size_t sealed_size = 0;
    nethernet_status status = nethernet_lan_packet_write(packet, signaling->plain, sizeof(signaling->plain),
                                                         &plain_size);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_lan_cipher_seal(&signaling->cipher, signaling->plain, plain_size, signaling->sealed,
                                           sizeof(signaling->sealed), &sealed_size);
    }

    if (status == NETHERNET_STATUS_OK && sealed_size > NETHERNET_UDP_RECEIVE_CAPACITY_LIMIT) {
        status = NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_address route = *destination;

    if (destination->port == signaling->local.port) {
        lan_refresh_host_addresses(signaling);
        route = nethernet_lan_route(destination, signaling->local.port, signaling->host_addresses,
                                    signaling->host_count);
    }

    char peer[NETHERNET_ADDRESS_TEXT_CAPACITY];
    nethernet_log_category *const tracer =
        nethernet_address_equal(&route, destination) ? NULL : lan_tracer(signaling, destination, peer);

    NETHERNET_LOG_FIELDS(tracer, NETHERNET_LOG_LEVEL_TRACE, "peer shares the port on this host; sending by broadcast",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_PORT, destination->port));

    return nethernet_udp_socket_send(signaling->socket, &route, signaling->sealed, sealed_size);
}

static void lan_handle_message(const nethernet_lan_signaling *signaling, const nethernet_lan_packet *packet,
                               const nethernet_address *source)
{
    nethernet_negotiation_signal signal = {0};
    const bool keepalive =
        packet->data_size == 0 || (packet->data_size == 4 && memcmp(packet->data, SIGNALING_VALUE_PING, 4) == 0);
    const char *ignored = NULL;

    if (packet->recipient_id != signaling->network_id) {
        ignored = "ignored, for another network ID";
    } else if (keepalive) {
        ignored = SIGNALING_VALUE_KEEPALIVE;
    } else if (nethernet_negotiation_signal_parse((const char *)packet->data, packet->data_size, &signal) !=
               NETHERNET_STATUS_OK) {
        ignored = "ignored, unreadable signal";
    }

    char peer[NETHERNET_ADDRESS_TEXT_CAPACITY];
    nethernet_log_category *const tracer = lan_tracer(signaling, source, peer);

    NETHERNET_LOG_FIELDS(tracer, NETHERNET_LOG_LEVEL_TRACE, "message received",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_SENDER, packet->sender_id),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_RECIPIENT, packet->recipient_id),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_BYTES, packet->data_size),
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_SIGNAL,
                                              ignored != NULL ? ignored
                                                              : nethernet_negotiation_kind_name(signal.kind)));

    if (ignored == NULL) {
        signaling->events.on_signal(signaling->context, packet->sender_id, source, &signal);
    }
}

static void lan_on_datagram(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    nethernet_lan_signaling *signaling = context;
    nethernet_lan_packet packet = {0};
    size_t plain_size = 0;
    char peer[NETHERNET_ADDRESS_TEXT_CAPACITY];
    nethernet_status status = nethernet_lan_cipher_open(&signaling->cipher, data, size, signaling->plain,
                                                        sizeof(signaling->plain), &plain_size);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_lan_packet_read(signaling->plain, plain_size, signaling->scratch, sizeof(signaling->scratch),
                                           &packet);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_log_category *const tracer = lan_tracer(signaling, source, peer);

        NETHERNET_LOG_FIELDS(tracer, NETHERNET_LOG_LEVEL_TRACE, "datagram dropped",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                             NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_BYTES, size),
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status)));

        return;
    }

    if (packet.sender_id == signaling->network_id) {
        nethernet_log_category *const tracer = lan_tracer(signaling, source, peer);

        NETHERNET_LOG_FIELDS(tracer, NETHERNET_LOG_LEVEL_TRACE, "own packet came back",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                             NETHERNET_LOG_INTEGER(NETHERNET_FIELD_KIND, packet.kind));

        return;
    }

    if (packet.kind != NETHERNET_LAN_PACKET_REQUEST && packet.sender_id != 0) {
        lan_learn_peer(signaling, packet.sender_id, source);
    }

    if (packet.kind == NETHERNET_LAN_PACKET_REQUEST) {
        nethernet_status sent = NETHERNET_STATUS_INVALID_STATE;

        if (signaling->server_data_size > 0 && !lan_may_reply(signaling)) {
            sent = NETHERNET_STATUS_LIMIT_REACHED;
        } else if (signaling->server_data_size > 0) {
            const nethernet_lan_packet response = {
                .kind = NETHERNET_LAN_PACKET_RESPONSE,
                .sender_id = signaling->network_id,
                .recipient_id = 0,
                .data = signaling->server_data,
                .data_size = signaling->server_data_size,
            };
            sent = lan_transmit(signaling, source, &response);
        }

        nethernet_log_category *const tracer = lan_tracer(signaling, source, peer);

        NETHERNET_LOG_FIELDS(tracer, NETHERNET_LOG_LEVEL_TRACE, "discovery request",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                             NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_SENDER, packet.sender_id),
                             NETHERNET_LOG_BOOLEAN(NETHERNET_FIELD_ANSWERED, sent == NETHERNET_STATUS_OK),
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(sent)));
    } else if (packet.kind == NETHERNET_LAN_PACKET_RESPONSE) {
        nethernet_log_category *const tracer = lan_tracer(signaling, source, peer);

        NETHERNET_LOG_FIELDS(tracer, NETHERNET_LOG_LEVEL_TRACE, "discovery response",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                             NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_NETWORK, packet.sender_id));

        if (signaling->events.on_response != NULL) {
            signaling->events.on_response(signaling->context, packet.sender_id, source, packet.data, packet.data_size);
        }
    } else if (packet.kind == NETHERNET_LAN_PACKET_MESSAGE) {
        lan_handle_message(signaling, &packet, source);
    }
}

nethernet_status nethernet_lan_signaling_open(nethernet_worker *worker, const nethernet_allocator *allocator,
                                              const nethernet_address *bind_address, const uint64_t network_id,
                                              const nethernet_lan_signaling_events *events, void *context,
                                              nethernet_lan_signaling **out_signaling)
{
    *out_signaling = NULL;

    if (network_id == 0 || events == NULL || events->on_signal == NULL || bind_address == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_lan_signaling *signaling =
        nethernet_allocate_zeroed(allocator, sizeof(*signaling), _Alignof(nethernet_lan_signaling));

    if (signaling == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    signaling->allocator = allocator;
    signaling->worker = worker;
    signaling->events = *events;
    signaling->context = context;
    signaling->network_id = network_id;
    nethernet_status status = nethernet_lan_cipher_init(&signaling->cipher);
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    options.broadcast = true;
    options.datagram_capacity = (uint32_t)NETHERNET_UDP_RECEIVE_CAPACITY_LIMIT;

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_udp_socket_open(nethernet_worker_loop(worker), bind_address, &options, lan_on_datagram,
                                           signaling, &signaling->socket);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_udp_socket_local_address(signaling->socket, &signaling->local);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_lan_signaling_close(signaling);

        return status;
    }

    *out_signaling = signaling;

    return NETHERNET_STATUS_OK;
}

void nethernet_lan_signaling_close(nethernet_lan_signaling *signaling)
{
    if (signaling == NULL) {
        return;
    }

    nethernet_udp_socket_close(signaling->socket);
    nethernet_lan_cipher_destroy(&signaling->cipher);
    nethernet_release(signaling->allocator, signaling, sizeof(*signaling));
}

nethernet_status nethernet_lan_signaling_set_server_data(nethernet_lan_signaling *signaling, const uint8_t *data,
                                                         const size_t size)
{
    if (size > NETHERNET_LAN_SERVER_DATA_LIMIT || (data == NULL && size > 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (size > 0) {
        memcpy(signaling->server_data, data, size);
    }

    signaling->server_data_size = size;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_lan_signaling_send(nethernet_lan_signaling *signaling, const uint64_t recipient_id,
                                              const nethernet_address *destination,
                                              const nethernet_negotiation_signal *signal)
{
    if (destination == NULL) {
        const lan_peer *peer = lan_find_peer(signaling, recipient_id);

        if (peer == NULL ||
            nethernet_worker_now_ms(signaling->worker) - peer->seen_ms >= NETHERNET_LAN_PEER_LIFETIME_MS) {
            return NETHERNET_STATUS_UNREACHABLE;
        }

        destination = &peer->address;
    }

    size_t size = 0;
    char *text = signaling->text;
    const nethernet_status status = nethernet_negotiation_signal_format(signal, text, sizeof(signaling->text), &size);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    const nethernet_address target = *destination;
    const nethernet_lan_packet packet = {
        .kind = NETHERNET_LAN_PACKET_MESSAGE,
        .sender_id = signaling->network_id,
        .recipient_id = recipient_id,
        .data = (const uint8_t *)text,
        .data_size = size,
    };

    const nethernet_status sent = lan_transmit(signaling, &target, &packet);
    char peer[NETHERNET_ADDRESS_TEXT_CAPACITY];
    nethernet_log_category *const tracer = lan_tracer(signaling, &target, peer);

    NETHERNET_LOG_FIELDS(tracer, NETHERNET_LOG_LEVEL_TRACE, "signal sent",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_SIGNAL, nethernet_negotiation_kind_name(signal->kind)),
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_NETWORK, recipient_id),
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(sent)));

    return sent;
}

nethernet_status nethernet_lan_signaling_request(nethernet_lan_signaling *signaling,
                                                 const nethernet_address *destination)
{
    const nethernet_lan_packet packet = {
        .kind = NETHERNET_LAN_PACKET_REQUEST,
        .sender_id = signaling->network_id,
        .recipient_id = 0,
        .data = NULL,
        .data_size = 0,
    };

    return lan_transmit(signaling, destination, &packet);
}

nethernet_address nethernet_lan_signaling_local_address(const nethernet_lan_signaling *signaling)
{
    return signaling->local;
}
