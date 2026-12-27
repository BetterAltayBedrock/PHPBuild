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
 * @file turn_client.c
 * @brief Client side of a TURN allocation over UDP.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/turn/turn_client.h"

#include <stdalign.h>
#include <stdbool.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "security/crypto/random.h"
#include "transport/ice/stun_constants.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"
#include "transport/turn/turn_channel_data.h"
#include "transport/turn/turn_constants.h"
#include "transport/turn/turn_credentials.h"
#include "transport/turn/turn_peer_table.h"
#include "transport/turn/turn_stream_framer.h"

#define TURN_MESSAGE_CAPACITY      512u
#define TURN_INDICATION_OVERHEAD   64u
#define TURN_REFRESH_MARGIN_S      60u
#define TURN_REFRESH_MINIMUM_S     30u
#define TURN_AUTH_RETRIES          3u
#define TURN_BUSY_RETRY_MS         1000u
#define TURN_PERMISSION_REFRESH_MS ((uint64_t)(NETHERNET_TURN_PERMISSION_LIFETIME_S - 60u) * 1000u)
#define TURN_CHANNEL_REFRESH_MS    ((uint64_t)(NETHERNET_TURN_CHANNEL_LIFETIME_S - 60u) * 1000u)
#define TURN_REFUSED_RETRY_MS      300000u

typedef enum turn_request_kind {
    TURN_REQUEST_ALLOCATE = 0,
    TURN_REQUEST_REFRESH,
    TURN_REQUEST_PERMISSION,
    TURN_REQUEST_CHANNEL,
} turn_request_kind;

typedef struct turn_transaction {
    bool used;
    turn_request_kind kind;
    uint8_t id[NETHERNET_STUN_TRANSACTION_ID_SIZE];
    uint8_t transmissions;
    uint8_t auth_retries;
    uint64_t next_ms;
    uint32_t lifetime_s;
    nethernet_turn_peer *peer;
} turn_transaction;

struct nethernet_turn_client {
    const nethernet_allocator *allocator;
    nethernet_turn_client_callbacks callbacks;
    nethernet_turn_client_state state;
    nethernet_turn_credentials credentials;
    nethernet_turn_peer_table peers;
    turn_transaction transactions[NETHERNET_TURN_TRANSACTION_LIMIT];
    nethernet_address relayed;
    bool reclaiming;
    bool stream;
    uint64_t refresh_ms;
    uint64_t maintenance_ms;
};

static const uint16_t turn_request_types[] = {
    NETHERNET_TURN_ALLOCATE_REQUEST,
    NETHERNET_TURN_REFRESH_REQUEST,
    NETHERNET_TURN_CREATE_PERMISSION_REQUEST,
    NETHERNET_TURN_CHANNEL_BIND_REQUEST,
};

static void turn_change_state(nethernet_turn_client *client, const nethernet_turn_client_state state,
                              const nethernet_status reason)
{
    client->state = state;
    client->callbacks.on_state(client->callbacks.context, state, reason);
}

static void turn_clear_transactions(nethernet_turn_client *client)
{
    memset(client->transactions, 0, sizeof(client->transactions));
}

static void turn_clear_peer_transactions(nethernet_turn_client *client, const nethernet_turn_peer *peer)
{
    for (size_t index = 0; index < NETHERNET_TURN_TRANSACTION_LIMIT; ++index) {
        if (client->transactions[index].used && client->transactions[index].peer == peer) {
            client->transactions[index].used = false;
            client->transactions[index].peer = NULL;
        }
    }
}

static void turn_reset_peers(nethernet_turn_client *client)
{
    nethernet_turn_peer_table_release(&client->peers);
    nethernet_turn_peer_table_init(&client->peers, client->allocator);
}

static void turn_fail(nethernet_turn_client *client, const nethernet_status reason)
{
    turn_clear_transactions(client);
    turn_reset_peers(client);
    client->refresh_ms = UINT64_MAX;
    turn_change_state(client, NETHERNET_TURN_CLIENT_FAILED, reason);
}

static bool turn_write_request(nethernet_turn_client *client, turn_transaction *transaction, const uint64_t now_ms)
{
    uint8_t buffer[TURN_MESSAGE_CAPACITY];
    nethernet_stun_writer writer;
    size_t size = 0;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), turn_request_types[transaction->kind],
                                transaction->id);

    if (transaction->kind == TURN_REQUEST_ALLOCATE) {
        static const uint8_t transport[4] = {NETHERNET_TURN_TRANSPORT_UDP, 0, 0, 0};
        nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_REQUESTED_TRANSPORT, transport, sizeof(transport));
    } else if (transaction->kind == TURN_REQUEST_REFRESH) {
        nethernet_stun_writer_add_u32(&writer, NETHERNET_TURN_ATTRIBUTE_LIFETIME, transaction->lifetime_s);
    } else {
        if (transaction->kind == TURN_REQUEST_CHANNEL) {
            const uint16_t channel = transaction->peer->channel;
            const uint8_t number[4] = {(uint8_t)(channel >> 8), (uint8_t)channel, 0, 0};
            nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_CHANNEL_NUMBER, number, sizeof(number));
        }

        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS,
                                              &transaction->peer->address);
    }

    if ((client->credentials.keyed &&
         nethernet_turn_credentials_sign(&client->credentials, &writer) != NETHERNET_STATUS_OK) ||
        nethernet_stun_writer_finish(&writer, true, &size) != NETHERNET_STATUS_OK) {
        return false;
    }

    if (client->stream) {
        transaction->transmissions = NETHERNET_TURN_TRANSMISSIONS;
        transaction->next_ms = now_ms + NETHERNET_TURN_STREAM_TIMEOUT_MS;
    } else {
        transaction->transmissions++;
        transaction->next_ms = now_ms + ((uint64_t)NETHERNET_TURN_RETRANSMIT_MS << (transaction->transmissions - 1u));
    }

    client->callbacks.send(client->callbacks.context, buffer, size);

    return true;
}

static turn_transaction *turn_request(nethernet_turn_client *client, const turn_request_kind kind,
                                      nethernet_turn_peer *peer, const uint32_t lifetime_s, const uint64_t now_ms)
{
    for (size_t index = 0; index < NETHERNET_TURN_TRANSACTION_LIMIT; ++index) {
        turn_transaction *transaction = &client->transactions[index];

        if (transaction->used) {
            continue;
        }

        if (nethernet_random_fill(transaction->id, sizeof(transaction->id)) != NETHERNET_STATUS_OK) {
            return NULL;
        }

        transaction->used = true;
        transaction->kind = kind;
        transaction->transmissions = 0;
        transaction->auth_retries = 0;
        transaction->lifetime_s = lifetime_s;
        transaction->peer = peer;

        if (!turn_write_request(client, transaction, now_ms)) {
            transaction->used = false;

            return NULL;
        }

        return transaction;
    }

    return NULL;
}

/* A new transaction identifier is required whenever the request changes, here after a new nonce. */
static bool turn_resend(nethernet_turn_client *client, turn_transaction *transaction, const uint64_t now_ms)
{
    if (transaction->auth_retries >= TURN_AUTH_RETRIES ||
        nethernet_random_fill(transaction->id, sizeof(transaction->id)) != NETHERNET_STATUS_OK) {
        return false;
    }

    transaction->auth_retries++;
    transaction->transmissions = 0;

    return turn_write_request(client, transaction, now_ms);
}

static void turn_allocate(nethernet_turn_client *client, const uint64_t now_ms)
{
    if (turn_request(client, TURN_REQUEST_ALLOCATE, NULL, 0, now_ms) == NULL) {
        turn_fail(client, NETHERNET_STATUS_CONNECTION_REFUSED);
    }
}

static void turn_lose(nethernet_turn_client *client, const uint64_t now_ms)
{
    turn_clear_transactions(client);
    turn_reset_peers(client);
    client->refresh_ms = UINT64_MAX;
    turn_change_state(client, NETHERNET_TURN_CLIENT_ALLOCATING, NETHERNET_STATUS_CLOSED);

    if (client->state == NETHERNET_TURN_CLIENT_ALLOCATING) {
        turn_allocate(client, now_ms);
    }
}

static void turn_peer_request(nethernet_turn_client *client, nethernet_turn_peer *peer, const uint64_t now_ms)
{
    if (peer->pending) {
        return;
    }

    bool assigned_now = false;

    if (peer->channel == 0 && !peer->without_channel) {
        assigned_now = nethernet_turn_peer_table_assign_channel(&client->peers, peer, now_ms);
    }

    const turn_request_kind kind = peer->channel != 0 ? TURN_REQUEST_CHANNEL : TURN_REQUEST_PERMISSION;

    if (turn_request(client, kind, peer, 0, now_ms) == NULL) {
        if (assigned_now) {
            nethernet_turn_peer_table_release_channel(&client->peers, peer, now_ms);
        }

        peer->due_ms = now_ms + TURN_BUSY_RETRY_MS;

        return;
    }

    peer->pending = true;
}

static uint32_t turn_read_lifetime(const nethernet_stun_message *message, const uint32_t fallback_s)
{
    uint32_t lifetime_s = 0;

    return nethernet_stun_message_read_u32(message, NETHERNET_TURN_ATTRIBUTE_LIFETIME, &lifetime_s) ? lifetime_s
                                                                                                    : fallback_s;
}

static void turn_schedule_refresh(nethernet_turn_client *client, const uint32_t lifetime_s, const uint64_t now_ms)
{
    const uint32_t wait_s = lifetime_s > TURN_REFRESH_MARGIN_S + TURN_REFRESH_MINIMUM_S
                                ? lifetime_s - TURN_REFRESH_MARGIN_S
                                : TURN_REFRESH_MINIMUM_S;
    client->refresh_ms = now_ms + ((uint64_t)wait_s * 1000u);
}

static nethernet_status turn_allocate_failure(const uint16_t code)
{
    switch (code) {
    case NETHERNET_STUN_ERROR_UNAUTHORIZED:
    case NETHERNET_TURN_ERROR_FORBIDDEN:
    case NETHERNET_TURN_ERROR_WRONG_CREDENTIALS:
        return NETHERNET_STATUS_AUTH_FAILED;
    case NETHERNET_TURN_ERROR_ALLOCATION_QUOTA_REACHED:
    case NETHERNET_TURN_ERROR_INSUFFICIENT_CAPACITY:
        return NETHERNET_STATUS_LIMIT_REACHED;
    default:
        return NETHERNET_STATUS_CONNECTION_REFUSED;
    }
}

static void turn_on_allocate(nethernet_turn_client *client, const nethernet_stun_message *message, const bool success,
                             const uint16_t code, const uint64_t now_ms)
{
    if (!success) {
        if (code == NETHERNET_TURN_ERROR_ALLOCATION_MISMATCH && !client->reclaiming) {
            /* An allocation left by an earlier run holds this 5-tuple; it is released before allocating again. */
            client->reclaiming = true;

            if (turn_request(client, TURN_REQUEST_REFRESH, NULL, 0, now_ms) == NULL) {
                turn_fail(client, NETHERNET_STATUS_CONNECTION_REFUSED);
            }

            return;
        }

        turn_fail(client, turn_allocate_failure(code));

        return;
    }

    if (nethernet_stun_message_read_xor_address(message, NETHERNET_STUN_ATTRIBUTE_XOR_RELAYED_ADDRESS,
                                                &client->relayed) != NETHERNET_STATUS_OK) {
        turn_fail(client, NETHERNET_STATUS_CONNECTION_REFUSED);

        return;
    }

    turn_schedule_refresh(client, turn_read_lifetime(message, NETHERNET_TURN_DEFAULT_LIFETIME_S), now_ms);
    client->maintenance_ms = now_ms + NETHERNET_TURN_MAINTENANCE_MS;
    turn_change_state(client, NETHERNET_TURN_CLIENT_READY, NETHERNET_STATUS_OK);
}

static void turn_on_refresh(nethernet_turn_client *client, const nethernet_stun_message *message, const bool success,
                            const uint16_t code, const uint32_t requested_s, const uint64_t now_ms)
{
    if (client->reclaiming) {
        client->reclaiming = false;
        turn_allocate(client, now_ms);

        return;
    }

    if (success) {
        turn_schedule_refresh(client, turn_read_lifetime(message, requested_s), now_ms);
    } else if (code == NETHERNET_TURN_ERROR_ALLOCATION_MISMATCH) {
        turn_lose(client, now_ms);
    } else {
        turn_fail(client, turn_allocate_failure(code));
    }
}

static void turn_on_peer(nethernet_turn_client *client, const turn_request_kind kind, nethernet_turn_peer *peer,
                         const bool success, const uint16_t code, const uint64_t now_ms)
{
    peer->pending = false;

    if (success) {
        peer->installed = true;
        peer->state = kind == TURN_REQUEST_CHANNEL || peer->state == NETHERNET_TURN_PEER_BOUND
                          ? NETHERNET_TURN_PEER_BOUND
                          : NETHERNET_TURN_PEER_PERMITTED;
        peer->due_ms = now_ms + (kind == TURN_REQUEST_CHANNEL ? TURN_CHANNEL_REFRESH_MS : TURN_PERMISSION_REFRESH_MS);

        return;
    }

    if (code == NETHERNET_TURN_ERROR_FORBIDDEN) {
        nethernet_turn_peer_table_release_channel(&client->peers, peer, now_ms);
        peer->installed = false;
        peer->state = NETHERNET_TURN_PEER_REFUSED;
        peer->due_ms = now_ms + TURN_REFUSED_RETRY_MS;

        return;
    }

    if (kind == TURN_REQUEST_CHANNEL && peer->state != NETHERNET_TURN_PEER_BOUND) {
        /* The server does not bind this peer; a permission and indications are used instead. */
        nethernet_turn_peer_table_release_channel(&client->peers, peer, now_ms);
        peer->without_channel = true;
        peer->due_ms = now_ms;

        return;
    }

    peer->due_ms = now_ms + NETHERNET_TURN_PEER_RETRY_MS;
}

static turn_transaction *turn_find(nethernet_turn_client *client, const uint8_t id[NETHERNET_STUN_TRANSACTION_ID_SIZE])
{
    for (size_t index = 0; index < NETHERNET_TURN_TRANSACTION_LIMIT; ++index) {
        turn_transaction *transaction = &client->transactions[index];

        if (transaction->used && memcmp(transaction->id, id, NETHERNET_STUN_TRANSACTION_ID_SIZE) == 0) {
            return transaction;
        }
    }

    return NULL;
}

static nethernet_status turn_on_response(nethernet_turn_client *client, const nethernet_stun_message *message,
                                         const uint64_t now_ms)
{
    turn_transaction *transaction = turn_find(client, message->transaction_id);

    if (transaction == NULL) {
        return NETHERNET_STATUS_OK;
    }

    const bool success = (message->type & NETHERNET_STUN_CLASS_MASK) == NETHERNET_STUN_CLASS_SUCCESS;
    uint16_t code = 0;

    if (success && client->credentials.keyed && !nethernet_turn_credentials_verify(&client->credentials, message)) {
        return NETHERNET_STATUS_IDENTITY_REJECTED;
    }

    if (!success && !nethernet_stun_message_read_error_code(message, &code)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if ((code == NETHERNET_STUN_ERROR_UNAUTHORIZED || code == NETHERNET_TURN_ERROR_STALE_NONCE) &&
        nethernet_turn_credentials_challenge(&client->credentials, message) == NETHERNET_STATUS_OK &&
        turn_resend(client, transaction, now_ms)) {
        return NETHERNET_STATUS_OK;
    }

    const turn_request_kind kind = transaction->kind;
    nethernet_turn_peer *peer = transaction->peer;
    const uint32_t requested_s = transaction->lifetime_s;
    transaction->used = false;
    transaction->peer = NULL;

    switch (kind) {
    case TURN_REQUEST_ALLOCATE:
        turn_on_allocate(client, message, success, code, now_ms);

        break;
    case TURN_REQUEST_REFRESH:
        turn_on_refresh(client, message, success, code, requested_s, now_ms);

        break;
    default:
        turn_on_peer(client, kind, peer, success, code, now_ms);

        break;
    }

    return NETHERNET_STATUS_OK;
}

static nethernet_status turn_on_data_indication(nethernet_turn_client *client, const nethernet_stun_message *message,
                                                const uint64_t now_ms)
{
    nethernet_address peer_address;
    const uint8_t *data = NULL;
    size_t size = 0;

    if (nethernet_stun_message_read_xor_address(message, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS, &peer_address) !=
            NETHERNET_STATUS_OK ||
        !nethernet_stun_message_find(message, NETHERNET_TURN_ATTRIBUTE_DATA, &data, &size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_turn_peer *peer = nethernet_turn_peer_table_find(&client->peers, &peer_address);

    if (peer != NULL) {
        peer->last_used_ms = now_ms;
    }

    client->callbacks.on_data(client->callbacks.context, &peer_address, data, size);

    return NETHERNET_STATUS_OK;
}

static nethernet_status turn_on_channel_data(nethernet_turn_client *client, const uint8_t *data, const size_t size,
                                             const uint64_t now_ms)
{
    uint16_t channel = 0;
    const uint8_t *payload = NULL;
    size_t payload_size = 0;

    if (nethernet_turn_channel_data_read(data, size, &channel, &payload, &payload_size) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    nethernet_turn_peer *peer = nethernet_turn_peer_table_find_channel(&client->peers, channel);

    if (peer == NULL || peer->state != NETHERNET_TURN_PEER_BOUND) {
        return NETHERNET_STATUS_OK;
    }

    peer->last_used_ms = now_ms;
    client->callbacks.on_data(client->callbacks.context, &peer->address, payload, payload_size);

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_turn_client_create(const nethernet_allocator *allocator, const char *username,
                                              const char *password, const nethernet_turn_client_callbacks *callbacks,
                                              nethernet_turn_client **out_client)
{
    *out_client = NULL;
    nethernet_turn_client *client = nethernet_allocate_zeroed(allocator, sizeof(*client),
                                                              alignof(nethernet_turn_client));

    if (client == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    if (nethernet_turn_credentials_init(&client->credentials, username, password) != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, client, sizeof(*client));

        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    client->allocator = allocator;
    client->callbacks = *callbacks;
    client->refresh_ms = UINT64_MAX;
    client->maintenance_ms = UINT64_MAX;
    nethernet_turn_peer_table_init(&client->peers, allocator);
    *out_client = client;

    return NETHERNET_STATUS_OK;
}

void nethernet_turn_client_use_stream(nethernet_turn_client *client)
{
    client->stream = true;
}

void nethernet_turn_client_destroy(nethernet_turn_client *client)
{
    if (client == NULL) {
        return;
    }

    nethernet_turn_peer_table_release(&client->peers);
    nethernet_turn_credentials_clear(&client->credentials);
    nethernet_release(client->allocator, client, sizeof(*client));
}

nethernet_status nethernet_turn_client_start(nethernet_turn_client *client, const uint64_t now_ms)
{
    if (client->state != NETHERNET_TURN_CLIENT_IDLE) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    client->state = NETHERNET_TURN_CLIENT_ALLOCATING;

    if (turn_request(client, TURN_REQUEST_ALLOCATE, NULL, 0, now_ms) == NULL) {
        client->state = NETHERNET_TURN_CLIENT_IDLE;

        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_turn_client_close(nethernet_turn_client *client, const uint64_t now_ms)
{
    if (client->state == NETHERNET_TURN_CLIENT_READY) {
        turn_clear_transactions(client);
        (void)turn_request(client, TURN_REQUEST_REFRESH, NULL, 0, now_ms);
    }

    turn_clear_transactions(client);
    turn_reset_peers(client);
    client->refresh_ms = UINT64_MAX;
    client->state = NETHERNET_TURN_CLIENT_CLOSED;
}

nethernet_status nethernet_turn_client_receive(nethernet_turn_client *client, const uint8_t *data, const size_t size,
                                               const uint64_t now_ms)
{
    if (client->state != NETHERNET_TURN_CLIENT_ALLOCATING && client->state != NETHERNET_TURN_CLIENT_READY) {
        return NETHERNET_STATUS_OK;
    }

    if (nethernet_turn_channel_data_is(data, size)) {
        return turn_on_channel_data(client, data, size, now_ms);
    }

    nethernet_stun_message message;

    if (nethernet_stun_message_parse(data, size, &message) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (message.type == NETHERNET_TURN_DATA_INDICATION) {
        return client->state == NETHERNET_TURN_CLIENT_READY ? turn_on_data_indication(client, &message, now_ms)
                                                            : NETHERNET_STATUS_OK;
    }

    const uint16_t message_class = message.type & NETHERNET_STUN_CLASS_MASK;

    if (message_class == NETHERNET_STUN_CLASS_SUCCESS || message_class == NETHERNET_STUN_CLASS_ERROR) {
        return turn_on_response(client, &message, now_ms);
    }

    return NETHERNET_STATUS_OK;
}

static void turn_write_data(nethernet_turn_client *client, const nethernet_turn_peer *peer, const uint8_t *data,
                            const size_t size)
{
    uint8_t buffer[NETHERNET_TURN_DATAGRAM_LIMIT + TURN_INDICATION_OVERHEAD];
    size_t written = 0;

    if (peer->state == NETHERNET_TURN_PEER_BOUND) {
        if (nethernet_turn_channel_data_write(peer->channel, data, size, buffer, sizeof(buffer), &written) !=
            NETHERNET_STATUS_OK) {
            return;
        }

        if (client->stream) {
            const size_t padding = nethernet_turn_stream_padding(written);
            memset(buffer + written, 0, padding);
            written += padding;
        }
    } else {
        static const uint8_t no_transaction[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {0};
        uint8_t id[NETHERNET_STUN_TRANSACTION_ID_SIZE];
        nethernet_stun_writer writer;

        if (nethernet_random_fill(id, sizeof(id)) != NETHERNET_STATUS_OK) {
            memcpy(id, no_transaction, sizeof(id));
        }

        nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_TURN_SEND_INDICATION, id);
        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS, &peer->address);
        nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_DATA, data, size);

        if (nethernet_stun_writer_finish(&writer, false, &written) != NETHERNET_STATUS_OK) {
            return;
        }
    }

    client->callbacks.send(client->callbacks.context, buffer, written);
}

nethernet_status nethernet_turn_client_send(nethernet_turn_client *client, const nethernet_address *peer_address,
                                            const uint8_t *data, const size_t size, const uint64_t now_ms)
{
    if (client->state != NETHERNET_TURN_CLIENT_READY) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    if (size > NETHERNET_TURN_DATAGRAM_LIMIT) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    nethernet_turn_peer *peer = nethernet_turn_peer_table_find(&client->peers, peer_address);

    if (peer == NULL) {
        peer = nethernet_turn_peer_table_add(&client->peers, peer_address, now_ms);

        if (peer == NULL) {
            return NETHERNET_STATUS_LIMIT_REACHED;
        }
    }

    peer->last_used_ms = now_ms;

    if (peer->state == NETHERNET_TURN_PEER_REFUSED) {
        if (now_ms < peer->due_ms) {
            return NETHERNET_STATUS_UNREACHABLE;
        }

        peer->state = NETHERNET_TURN_PEER_NEW;
        peer->without_channel = false;
    }

    if (!peer->installed && now_ms >= peer->due_ms) {
        turn_peer_request(client, peer, now_ms);
    }

    turn_write_data(client, peer, data, size);

    return NETHERNET_STATUS_OK;
}

static void turn_on_timeout(nethernet_turn_client *client, turn_transaction *transaction, const uint64_t now_ms)
{
    const turn_request_kind kind = transaction->kind;
    nethernet_turn_peer *peer = transaction->peer;
    transaction->used = false;
    transaction->peer = NULL;

    if (kind == TURN_REQUEST_REFRESH && client->reclaiming) {
        client->reclaiming = false;
        turn_allocate(client, now_ms);
    } else if (kind == TURN_REQUEST_ALLOCATE || kind == TURN_REQUEST_REFRESH) {
        turn_fail(client, NETHERNET_STATUS_TIMED_OUT);
    } else {
        peer->pending = false;

        if (kind == TURN_REQUEST_CHANNEL && peer->state != NETHERNET_TURN_PEER_BOUND) {
            nethernet_turn_peer_table_release_channel(&client->peers, peer, now_ms);
        }

        peer->due_ms = now_ms + NETHERNET_TURN_PEER_RETRY_MS;
    }
}

static void turn_maintain(nethernet_turn_client *client, const uint64_t now_ms)
{
    nethernet_turn_peer *peer = client->peers.first;

    while (peer != NULL) {
        nethernet_turn_peer *next = peer->next;
        const bool idle = now_ms - peer->last_used_ms >= NETHERNET_TURN_PEER_IDLE_MS;

        if (!peer->pending && idle && (now_ms >= peer->due_ms || peer->state == NETHERNET_TURN_PEER_REFUSED)) {
            turn_clear_peer_transactions(client, peer);
            nethernet_turn_peer_table_remove(&client->peers, peer, now_ms);
        } else if (!peer->pending && peer->state != NETHERNET_TURN_PEER_REFUSED && now_ms >= peer->due_ms) {
            turn_peer_request(client, peer, now_ms);
        }

        peer = next;
    }
}

static bool turn_refresh_in_flight(const nethernet_turn_client *client)
{
    for (size_t index = 0; index < NETHERNET_TURN_TRANSACTION_LIMIT; ++index) {
        if (client->transactions[index].used && client->transactions[index].kind == TURN_REQUEST_REFRESH) {
            return true;
        }
    }

    return false;
}

/* Retransmits or expires the transactions that are due; returns false when the client stopped. */
static bool turn_poll_transactions(nethernet_turn_client *client, const uint64_t now_ms)
{
    for (size_t index = 0; index < NETHERNET_TURN_TRANSACTION_LIMIT; ++index) {
        turn_transaction *transaction = &client->transactions[index];

        if (!transaction->used || transaction->next_ms > now_ms) {
            continue;
        }

        if (transaction->transmissions >= NETHERNET_TURN_TRANSMISSIONS) {
            turn_on_timeout(client, transaction, now_ms);
        } else if (!turn_write_request(client, transaction, now_ms)) {
            transaction->next_ms = now_ms + TURN_BUSY_RETRY_MS;
        }

        if (client->state != NETHERNET_TURN_CLIENT_ALLOCATING && client->state != NETHERNET_TURN_CLIENT_READY) {
            return false;
        }
    }

    return true;
}

/* Refreshes the allocation and maintains the peers when their times come. */
static void turn_poll_allocation(nethernet_turn_client *client, const uint64_t now_ms)
{
    if (now_ms >= client->refresh_ms && !turn_refresh_in_flight(client)) {
        const bool sent =
            turn_request(client, TURN_REQUEST_REFRESH, NULL, NETHERNET_TURN_DEFAULT_LIFETIME_S, now_ms) != NULL;
        client->refresh_ms = sent ? UINT64_MAX : now_ms + TURN_BUSY_RETRY_MS;
    }

    if (now_ms >= client->maintenance_ms) {
        client->maintenance_ms = now_ms + NETHERNET_TURN_MAINTENANCE_MS;
        turn_maintain(client, now_ms);
    }
}

uint64_t nethernet_turn_client_poll(nethernet_turn_client *client, const uint64_t now_ms)
{
    if (!turn_poll_transactions(client, now_ms)) {
        return UINT64_MAX;
    }

    const bool ready = client->state == NETHERNET_TURN_CLIENT_READY;

    if (ready) {
        turn_poll_allocation(client, now_ms);
    }

    uint64_t next = UINT64_MAX;

    for (size_t index = 0; index < NETHERNET_TURN_TRANSACTION_LIMIT; ++index) {
        if (client->transactions[index].used && client->transactions[index].next_ms < next) {
            next = client->transactions[index].next_ms;
        }
    }

    if (ready && client->refresh_ms < next) {
        next = client->refresh_ms;
    }

    if (ready && client->maintenance_ms < next) {
        next = client->maintenance_ms;
    }

    return next;
}

nethernet_turn_client_state nethernet_turn_client_state_of(const nethernet_turn_client *client)
{
    return client->state;
}

const nethernet_address *nethernet_turn_client_relayed(const nethernet_turn_client *client)
{
    return client->state == NETHERNET_TURN_CLIENT_READY ? &client->relayed : NULL;
}

size_t nethernet_turn_client_peer_count(const nethernet_turn_client *client)
{
    return client->peers.count;
}
