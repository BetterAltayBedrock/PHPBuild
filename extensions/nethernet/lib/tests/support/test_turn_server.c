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
 * @file test_turn_server.c
 * @brief TURN server double over UDP on loopback.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "test_turn_server.h"

#include <stdbool.h>
#include <string.h>

#include "core/concurrency/atomic.h"
#include "core/concurrency/thread/thread.h"
#include "core/memory/default_allocator.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/byte_stream/byte_stream.h"
#include "platform/net/event_loop/event_loop.h"
#include "platform/net/tcp_listener/tcp_listener.h"
#include "platform/net/tcp_stream/tcp_stream.h"
#include "platform/net/udp_socket/udp_socket.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/digest.h"
#include "security/crypto/hmac_key.h"
#include "security/dtls/dtls_transport.h"
#include "security/tls/tls_profile.h"
#include "security/tls/tls_stream.h"
#include "transport/ice/stun_constants.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"
#include "transport/turn/turn_channel_data.h"
#include "transport/turn/turn_constants.h"
#include "transport/turn/turn_stream_framer.h"
#include "test_certificates.h"

#define TURN_DOUBLE_REALM       "nethernet.test"
#define TURN_DOUBLE_ALLOCATIONS 8
#define TURN_DOUBLE_PERMISSIONS 32
#define TURN_DOUBLE_CHANNELS    32
#define TURN_DOUBLE_CONNECTIONS 8

typedef struct turn_double_channel {
    uint16_t number;
    nethernet_address peer;
} turn_double_channel;

typedef struct turn_double_allocation {
    test_turn_server *server;
    bool used;
    nethernet_address client;
    nethernet_udp_socket *relay;
    nethernet_address relayed;
    size_t permission_count;
    nethernet_address permissions[TURN_DOUBLE_PERMISSIONS];
    size_t channel_count;
    turn_double_channel channels[TURN_DOUBLE_CHANNELS];
} turn_double_allocation;

/* Client connected over TCP or TLS. */
typedef struct turn_double_connection {
    test_turn_server *server;
    bool used;
    bool has_stream;
    nethernet_byte_stream stream;
    nethernet_address client;
    nethernet_turn_stream_framer framer;
} turn_double_connection;

struct test_turn_server {
    nethernet_event_loop *loop;
    nethernet_udp_socket *socket;
    nethernet_tcp_listener *tcp;
    nethernet_tcp_listener *tls;
    nethernet_tls_profile *profile;
    nethernet_tls_profile *datagram_profile;
    nethernet_dtls_transport *dtls;
    nethernet_address dtls_client;
    nethernet_atomic_u32 dtls_clients;
    uint16_t tcp_port;
    uint16_t tls_port;
    nethernet_atomic_u32 stream_clients;
    turn_double_connection connections[TURN_DOUBLE_CONNECTIONS];
    nethernet_thread *thread;
    nethernet_address local;
    nethernet_hmac_key key;
    nethernet_atomic_u32 stop;
    nethernet_atomic_u32 allocations;
    nethernet_atomic_u32 relayed_out;
    nethernet_atomic_u32 relayed_in;
    nethernet_atomic_u32 releases;
    turn_double_allocation slots[TURN_DOUBLE_ALLOCATIONS];
};

static test_turn_server instance;

static bool double_same_ip(const nethernet_address *left, const nethernet_address *right)
{
    return left->family == right->family &&
           memcmp(left->ip, right->ip, left->family == NETHERNET_ADDRESS_IPV4 ? 4 : 16) == 0;
}

static bool double_same_address(const nethernet_address *left, const nethernet_address *right)
{
    return double_same_ip(left, right) && left->port == right->port;
}

static turn_double_allocation *double_find(test_turn_server *server, const nethernet_address *client)
{
    for (size_t index = 0; index < TURN_DOUBLE_ALLOCATIONS; ++index) {
        if (server->slots[index].used && double_same_address(&server->slots[index].client, client)) {
            return &server->slots[index];
        }
    }

    return NULL;
}

static bool double_permitted(const turn_double_allocation *allocation, const nethernet_address *peer)
{
    for (size_t index = 0; index < allocation->permission_count; ++index) {
        if (double_same_ip(&allocation->permissions[index], peer)) {
            return true;
        }
    }

    return false;
}

/* Sends to a client over its connection when it has one, otherwise as a datagram. */
static void double_send_to_client(test_turn_server *server, const nethernet_address *client, const uint8_t *data,
                                  const size_t size)
{
    static const uint8_t padding[4] = {0};

    for (size_t index = 0; index < TURN_DOUBLE_CONNECTIONS; ++index) {
        const turn_double_connection *connection = &server->connections[index];

        if (connection->used && connection->has_stream && double_same_address(&connection->client, client)) {
            (void)nethernet_byte_stream_write(connection->stream, data, size);

            if (nethernet_turn_stream_padding(size) != 0) {
                (void)nethernet_byte_stream_write(connection->stream, padding, nethernet_turn_stream_padding(size));
            }

            return;
        }
    }

    if (server->dtls != NULL && double_same_address(&server->dtls_client, client)) {
        (void)nethernet_dtls_transport_send(server->dtls, data, size);

        return;
    }

    (void)nethernet_udp_socket_send(server->socket, client, data, size);
}

static void double_permit(turn_double_allocation *allocation, const nethernet_address *peer)
{
    if (!double_permitted(allocation, peer) && allocation->permission_count < TURN_DOUBLE_PERMISSIONS) {
        allocation->permissions[allocation->permission_count++] = *peer;
    }
}

static void double_reply(test_turn_server *server, const nethernet_address *client,
                         const nethernet_stun_message *request, const uint16_t type, const uint16_t error,
                         const turn_double_allocation *allocation, const uint32_t lifetime)
{
    uint8_t buffer[512];
    nethernet_stun_writer writer;
    size_t size = 0;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), type, request->transaction_id);

    if (error != 0) {
        nethernet_stun_writer_add_error_code(&writer, error, "Error");
    }

    if (error == NETHERNET_STUN_ERROR_UNAUTHORIZED) {
        nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_REALM, TURN_DOUBLE_REALM,
                                  strlen(TURN_DOUBLE_REALM));
        nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_NONCE, "nonce-1", 7);
    }

    if (allocation != NULL) {
        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_RELAYED_ADDRESS,
                                              &allocation->relayed);
        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, client);
    }

    if (lifetime != 0) {
        nethernet_stun_writer_add_u32(&writer, NETHERNET_TURN_ATTRIBUTE_LIFETIME, lifetime);
    }

    if (error == 0) {
        (void)nethernet_stun_writer_add_integrity(&writer, &server->key);
    }

    if (nethernet_stun_writer_finish(&writer, true, &size) == NETHERNET_STATUS_OK) {
        double_send_to_client(server, client, buffer, size);
    }
}

static void double_on_peer(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    const turn_double_allocation *allocation = context;
    test_turn_server *server = allocation->server;
    uint8_t buffer[2200];
    size_t written = 0;

    if (!allocation->used || !double_permitted(allocation, source)) {
        return;
    }

    for (size_t index = 0; index < allocation->channel_count; ++index) {
        if (double_same_address(&allocation->channels[index].peer, source)) {
            if (nethernet_turn_channel_data_write(allocation->channels[index].number, data, size, buffer,
                                                  sizeof(buffer), &written) == NETHERNET_STATUS_OK) {
                double_send_to_client(server, &allocation->client, buffer, written);
                nethernet_atomic_u32_fetch_add(&server->relayed_in, 1);
            }

            return;
        }
    }

    static const uint8_t id[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {7};
    nethernet_stun_writer writer;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_TURN_DATA_INDICATION, id);
    nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS, source);
    nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_DATA, data, size);

    if (nethernet_stun_writer_finish(&writer, false, &written) == NETHERNET_STATUS_OK) {
        double_send_to_client(server, &allocation->client, buffer, written);
        nethernet_atomic_u32_fetch_add(&server->relayed_in, 1);
    }
}

static void double_release(turn_double_allocation *allocation)
{
    nethernet_udp_socket_close(allocation->relay);
    allocation->relay = NULL;
    allocation->used = false;
}

static void double_allocate(test_turn_server *server, const nethernet_address *client,
                            const nethernet_stun_message *request)
{
    turn_double_allocation *allocation = NULL;

    if (double_find(server, client) != NULL) {
        double_reply(server, client, request, NETHERNET_TURN_ALLOCATE_ERROR, NETHERNET_TURN_ERROR_ALLOCATION_MISMATCH,
                     NULL, 0);

        return;
    }

    for (size_t index = 0; index < TURN_DOUBLE_ALLOCATIONS && allocation == NULL; ++index) {
        allocation = server->slots[index].used ? NULL : &server->slots[index];
    }

    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);

    if (allocation == NULL) {
        double_reply(server, client, request, NETHERNET_TURN_ALLOCATE_ERROR, 486, NULL, 0);

        return;
    }

    memset(allocation, 0, sizeof(*allocation));
    allocation->server = server;

    if (nethernet_udp_socket_open(server->loop, &loopback, &options, double_on_peer, allocation, &allocation->relay) !=
            NETHERNET_STATUS_OK ||
        nethernet_udp_socket_local_address(allocation->relay, &allocation->relayed) != NETHERNET_STATUS_OK) {
        nethernet_udp_socket_close(allocation->relay);
        double_reply(server, client, request, NETHERNET_TURN_ALLOCATE_ERROR, 508, NULL, 0);

        return;
    }

    allocation->used = true;
    allocation->client = *client;
    nethernet_atomic_u32_fetch_add(&server->allocations, 1);
    double_reply(server, client, request, NETHERNET_TURN_ALLOCATE_SUCCESS, 0, allocation, 600);
}

static bool double_authenticated(test_turn_server *server, const nethernet_address *client,
                                 const nethernet_stun_message *request)
{
    const uint8_t *value = NULL;
    size_t size = 0;

    if (!nethernet_stun_message_find(request, NETHERNET_STUN_ATTRIBUTE_USERNAME, &value, &size) ||
        size != strlen(TEST_TURN_USERNAME) || memcmp(value, TEST_TURN_USERNAME, size) != 0 ||
        !nethernet_stun_message_check_integrity(request, &server->key)) {
        const uint16_t error_type = (uint16_t)(request->type | 0x0110u);
        double_reply(server, client, request, error_type, NETHERNET_STUN_ERROR_UNAUTHORIZED, NULL, 0);

        return false;
    }

    return true;
}

static void double_request(test_turn_server *server, const nethernet_address *client,
                           const nethernet_stun_message *request)
{
    if (!double_authenticated(server, client, request)) {
        return;
    }

    if (request->type == NETHERNET_TURN_ALLOCATE_REQUEST) {
        double_allocate(server, client, request);

        return;
    }

    turn_double_allocation *allocation = double_find(server, client);
    const uint16_t error_type = (uint16_t)(request->type | 0x0110u);
    const uint16_t success_type = (uint16_t)(request->type | 0x0100u);
    nethernet_address peer;

    if (allocation == NULL) {
        double_reply(server, client, request, error_type, NETHERNET_TURN_ERROR_ALLOCATION_MISMATCH, NULL, 0);

        return;
    }

    if (request->type == NETHERNET_TURN_REFRESH_REQUEST) {
        uint32_t lifetime = NETHERNET_TURN_DEFAULT_LIFETIME_S;
        (void)nethernet_stun_message_read_u32(request, NETHERNET_TURN_ATTRIBUTE_LIFETIME, &lifetime);

        if (lifetime == 0) {
            double_release(allocation);
            nethernet_atomic_u32_fetch_add(&server->releases, 1);
        }

        double_reply(server, client, request, success_type, 0, NULL, lifetime);

        return;
    }

    if (nethernet_stun_message_read_xor_address(request, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS, &peer) !=
        NETHERNET_STATUS_OK) {
        double_reply(server, client, request, error_type, NETHERNET_STUN_ERROR_BAD_REQUEST, NULL, 0);

        return;
    }

    if (request->type == NETHERNET_TURN_CHANNEL_BIND_REQUEST) {
        const uint8_t *number = NULL;
        size_t size = 0;

        if (!nethernet_stun_message_find(request, NETHERNET_TURN_ATTRIBUTE_CHANNEL_NUMBER, &number, &size) ||
            size != 4 || allocation->channel_count == TURN_DOUBLE_CHANNELS) {
            double_reply(server, client, request, error_type, NETHERNET_STUN_ERROR_BAD_REQUEST, NULL, 0);

            return;
        }

        turn_double_channel *channel = &allocation->channels[allocation->channel_count++];
        channel->number = (uint16_t)((unsigned int)number[0] << 8 | number[1]);
        channel->peer = peer;
    }

    double_permit(allocation, &peer);
    double_reply(server, client, request, success_type, 0, NULL, 0);
}

static void double_send_to_peer(test_turn_server *server, turn_double_allocation *allocation,
                                const nethernet_address *peer, const uint8_t *data, const size_t size)
{
    if (double_permitted(allocation, peer) &&
        nethernet_udp_socket_send(allocation->relay, peer, data, size) == NETHERNET_STATUS_OK) {
        nethernet_atomic_u32_fetch_add(&server->relayed_out, 1);
    }
}

/* Handles one TURN message of a client, whichever transport carried it. */
static void double_message(test_turn_server *server, const nethernet_address *source, const uint8_t *data,
                           const size_t size)
{
    turn_double_allocation *allocation = double_find(server, source);

    if (nethernet_turn_channel_data_is(data, size)) {
        uint16_t number = 0;
        const uint8_t *payload = NULL;
        size_t payload_size = 0;

        if (allocation == NULL ||
            nethernet_turn_channel_data_read(data, size, &number, &payload, &payload_size) != NETHERNET_STATUS_OK) {
            return;
        }

        for (size_t index = 0; index < allocation->channel_count; ++index) {
            if (allocation->channels[index].number == number) {
                double_send_to_peer(server, allocation, &allocation->channels[index].peer, payload, payload_size);
            }
        }

        return;
    }

    nethernet_stun_message message;

    if (nethernet_stun_message_parse(data, size, &message) != NETHERNET_STATUS_OK) {
        return;
    }

    if (message.type == NETHERNET_TURN_SEND_INDICATION) {
        nethernet_address peer;
        const uint8_t *payload = NULL;
        size_t payload_size = 0;

        if (allocation != NULL &&
            nethernet_stun_message_read_xor_address(&message, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS, &peer) ==
                NETHERNET_STATUS_OK &&
            nethernet_stun_message_find(&message, NETHERNET_TURN_ATTRIBUTE_DATA, &payload, &payload_size)) {
            double_send_to_peer(server, allocation, &peer, payload, payload_size);
        }

        return;
    }

    if ((message.type & 0x0110u) == 0) {
        double_request(server, source, &message);
    }
}

static void double_dtls_send(void *context, const uint8_t *data, const size_t size)
{
    test_turn_server *server = context;

    (void)nethernet_udp_socket_send(server->socket, &server->dtls_client, data, size);
}

static void double_dtls_data(void *context, const uint8_t *data, const size_t size)
{
    test_turn_server *server = context;

    double_message(server, &server->dtls_client, data, size);
}

static void double_dtls_state(void *context, const nethernet_dtls_state state, const nethernet_status reason)
{
    (void)reason;
    test_turn_server *server = context;

    if (state == NETHERNET_DTLS_STATE_CONNECTED) {
        nethernet_atomic_u32_fetch_add(&server->dtls_clients, 1);
    }
}

/* DTLS records start with a content type between 20 and 63; STUN and ChannelData never do. */
static bool double_is_dtls(const uint8_t *data, const size_t size)
{
    return size > 0 && data[0] >= 20 && data[0] <= 63;
}

/* One DTLS client at a time: a record from another address starts a new handshake. */
static void double_dtls_receive(test_turn_server *server, const nethernet_address *source, const uint8_t *data,
                                const size_t size)
{
    const nethernet_dtls_transport_callbacks callbacks = {
        .send = double_dtls_send,
        .on_data = double_dtls_data,
        .on_state = double_dtls_state,
        .context = server,
    };

    if (server->dtls == NULL || !double_same_address(&server->dtls_client, source)) {
        nethernet_dtls_transport_destroy(server->dtls);
        server->dtls = NULL;
        server->dtls_client = *source;

        if (nethernet_dtls_transport_create_for_server(nethernet_default_allocator(), server->datagram_profile,
                                                       NETHERNET_DTLS_ROLE_SERVER, NULL, &callbacks,
                                                       &server->dtls) != NETHERNET_STATUS_OK) {
            return;
        }

        nethernet_dtls_transport_start(server->dtls, nethernet_monotonic_clock_now_ms());
    }

    nethernet_dtls_transport_receive(server->dtls, data, size, nethernet_monotonic_clock_now_ms());
}

static void double_receive(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    test_turn_server *server = context;

    if (double_is_dtls(data, size)) {
        double_dtls_receive(server, source, data, size);
    } else {
        double_message(server, source, data, size);
    }
}

static void double_stream_message(void *context, const uint8_t *data, const size_t size)
{
    const turn_double_connection *connection = context;
    double_receive(connection->server, &connection->client, data, size);
}

static void double_stream_data(void *context, const uint8_t *data, const size_t size)
{
    turn_double_connection *connection = context;

    if (nethernet_turn_stream_framer_feed(&connection->framer, data, size, double_stream_message, connection) !=
        NETHERNET_STATUS_OK) {
        connection->has_stream = false;
        nethernet_byte_stream_close(connection->stream);
        connection->used = false;
    }
}

static void double_stream_ready(void *context)
{
    (void)context;
}

/* An allocation ends with the connection that made it. */
static void double_stream_closed(void *context, const nethernet_status reason)
{
    (void)reason;
    turn_double_connection *connection = context;
    turn_double_allocation *allocation = double_find(connection->server, &connection->client);

    if (allocation != NULL) {
        double_release(allocation);
    }

    connection->has_stream = false;
    connection->used = false;
}

static const nethernet_tcp_stream_events double_stream_events = {
    .on_connected = double_stream_ready,
    .on_data = double_stream_data,
    .on_closed = double_stream_closed,
};

static turn_double_connection *double_connection(test_turn_server *server, const nethernet_tcp_stream *stream)
{
    for (size_t index = 0; index < TURN_DOUBLE_CONNECTIONS; ++index) {
        turn_double_connection *connection = &server->connections[index];

        if (!connection->used) {
            memset(connection, 0, sizeof(*connection));
            connection->server = server;
            connection->used = true;
            connection->client = nethernet_tcp_stream_remote_address(stream);
            nethernet_turn_stream_framer_init(&connection->framer);
            nethernet_atomic_u32_fetch_add(&server->stream_clients, 1);

            return connection;
        }
    }

    return NULL;
}

static void double_accept_tcp(void *context, nethernet_tcp_stream *stream)
{
    turn_double_connection *connection = double_connection(context, stream);

    if (connection == NULL) {
        nethernet_tcp_stream_close(stream);

        return;
    }

    nethernet_tcp_stream_attach(stream, &double_stream_events, connection);
    connection->stream = nethernet_byte_stream_for_tcp(stream);
    connection->has_stream = true;
}

static void double_accept_tls(void *context, nethernet_tcp_stream *stream)
{
    test_turn_server *server = context;
    turn_double_connection *connection = double_connection(server, stream);
    nethernet_tls_stream *tls = NULL;

    if (connection == NULL) {
        nethernet_tcp_stream_close(stream);

        return;
    }

    if (nethernet_tls_stream_accept(nethernet_default_allocator(), server->profile, stream, &double_stream_events,
                                    connection, &tls) != NETHERNET_STATUS_OK) {
        connection->used = false;

        return;
    }

    connection->stream = nethernet_byte_stream_for_tls(tls);
    connection->has_stream = true;
}

/* Opens the TCP and TLS listeners next to the datagram socket. */
static bool double_listen(test_turn_server *server)
{
    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    nethernet_address bound;

    if (nethernet_tls_profile_create_server(nethernet_default_allocator(), test_server_certificate_pem,
                                            strlen(test_server_certificate_pem), test_server_key_pem,
                                            strlen(test_server_key_pem), &server->profile) != NETHERNET_STATUS_OK ||
        nethernet_tls_profile_create_datagram_server(
            nethernet_default_allocator(), test_server_certificate_pem, strlen(test_server_certificate_pem),
            test_server_key_pem, strlen(test_server_key_pem), &server->datagram_profile) != NETHERNET_STATUS_OK ||
        nethernet_tcp_listener_open(server->loop, &loopback, 8, double_accept_tcp, server, &server->tcp) !=
            NETHERNET_STATUS_OK ||
        nethernet_tcp_listener_local_address(server->tcp, &bound) != NETHERNET_STATUS_OK) {
        return false;
    }

    server->tcp_port = bound.port;

    if (nethernet_tcp_listener_open(server->loop, &loopback, 8, double_accept_tls, server, &server->tls) !=
            NETHERNET_STATUS_OK ||
        nethernet_tcp_listener_local_address(server->tls, &bound) != NETHERNET_STATUS_OK) {
        return false;
    }

    server->tls_port = bound.port;

    return true;
}

static void double_close(test_turn_server *server)
{
    for (size_t index = 0; index < TURN_DOUBLE_CONNECTIONS; ++index) {
        turn_double_connection *connection = &server->connections[index];

        if (connection->used && connection->has_stream) {
            connection->has_stream = false;
            nethernet_byte_stream_close(connection->stream);
        }

        connection->used = false;
    }

    for (size_t index = 0; index < TURN_DOUBLE_ALLOCATIONS; ++index) {
        if (server->slots[index].used) {
            double_release(&server->slots[index]);
        }
    }

    if (server->tcp != NULL) {
        nethernet_tcp_listener_close(server->tcp);
    }

    if (server->tls != NULL) {
        nethernet_tcp_listener_close(server->tls);
    }

    nethernet_udp_socket_close(server->socket);
    nethernet_event_loop_prepare_wait(server->loop);
    (void)nethernet_event_loop_wait(server->loop, 0);
    nethernet_event_loop_destroy(server->loop);
    nethernet_dtls_transport_destroy(server->dtls);
    nethernet_tls_profile_destroy(server->profile);
    nethernet_tls_profile_destroy(server->datagram_profile);
    nethernet_hmac_key_destroy(&server->key);
    server->dtls = NULL;
    server->datagram_profile = NULL;
    server->tcp = NULL;
    server->tls = NULL;
    server->socket = NULL;
    server->profile = NULL;
}

static void double_run(void *argument)
{
    const test_turn_server *server = argument;

    while (nethernet_atomic_u32_load(&server->stop) == 0) {
        nethernet_event_loop_prepare_wait(server->loop);
        (void)nethernet_event_loop_wait(server->loop, 20);
    }
}

test_turn_server *test_turn_server_start(void)
{
    test_turn_server *server = &instance;
    memset(server->slots, 0, sizeof(server->slots));
    memset(server->connections, 0, sizeof(server->connections));
    server->tcp = NULL;
    server->tls = NULL;
    server->socket = NULL;
    server->profile = NULL;
    nethernet_atomic_u32_store(&server->stream_clients, 0);
    nethernet_atomic_u32_store(&server->dtls_clients, 0);
    nethernet_atomic_u32_store(&server->stop, 0);
    nethernet_atomic_u32_store(&server->allocations, 0);
    nethernet_atomic_u32_store(&server->relayed_out, 0);
    nethernet_atomic_u32_store(&server->relayed_in, 0);
    nethernet_atomic_u32_store(&server->releases, 0);
    uint8_t key[NETHERNET_MD5_SIZE];
    static const char joined[] = TEST_TURN_USERNAME ":" TURN_DOUBLE_REALM ":" TEST_TURN_PASSWORD;
    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);

    if (nethernet_crypto_library_acquire() != NETHERNET_STATUS_OK ||
        nethernet_digest_md5(joined, sizeof(joined) - 1, key) != NETHERNET_STATUS_OK ||
        nethernet_hmac_key_import_sha1(&server->key, key, sizeof(key)) != NETHERNET_STATUS_OK) {
        return NULL;
    }

    if (nethernet_event_loop_create(nethernet_default_allocator(), &server->loop) != NETHERNET_STATUS_OK) {
        nethernet_hmac_key_destroy(&server->key);

        return NULL;
    }

    if (nethernet_udp_socket_open(server->loop, &loopback, &options, double_receive, server, &server->socket) ==
        NETHERNET_STATUS_OK &&
        nethernet_udp_socket_local_address(server->socket, &server->local) == NETHERNET_STATUS_OK &&
        double_listen(server) &&
        nethernet_thread_start(nethernet_default_allocator(), "test-turn", double_run, server, &server->thread) ==
        NETHERNET_STATUS_OK) {
        return server;
    }

    double_close(server);

    return NULL;
}

uint16_t test_turn_server_port(const test_turn_server *server)
{
    return server->local.port;
}

uint16_t test_turn_server_tcp_port(const test_turn_server *server)
{
    return server->tcp_port;
}

uint16_t test_turn_server_tls_port(const test_turn_server *server)
{
    return server->tls_port;
}

uint32_t test_turn_server_dtls_clients(test_turn_server *server)
{
    return nethernet_atomic_u32_load(&server->dtls_clients);
}

uint32_t test_turn_server_stream_clients(test_turn_server *server)
{
    return nethernet_atomic_u32_load(&server->stream_clients);
}

uint32_t test_turn_server_allocations(test_turn_server *server)
{
    return nethernet_atomic_u32_load(&server->allocations);
}

uint32_t test_turn_server_relayed_out(test_turn_server *server)
{
    return nethernet_atomic_u32_load(&server->relayed_out);
}

uint32_t test_turn_server_relayed_in(const test_turn_server *server)
{
    return nethernet_atomic_u32_load(&server->relayed_in);
}

uint32_t test_turn_server_releases(test_turn_server *server)
{
    return nethernet_atomic_u32_load(&server->releases);
}

void test_turn_server_stop(test_turn_server *server)
{
    nethernet_atomic_u32_store(&server->stop, 1);
    nethernet_event_loop_wake(server->loop);
    nethernet_thread_join(server->thread);
    double_close(server);
}
