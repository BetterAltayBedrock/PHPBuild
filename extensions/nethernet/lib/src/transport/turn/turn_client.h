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
 * @file turn_client.h
 * @brief Client side of a TURN allocation over UDP (RFC 8656): allocation with long-term credentials, refreshes,
 * permissions, channel bindings and the relaying of datagrams to and from peers. It performs no I/O and reads no clock.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_TURN_TURN_CLIENT_H
#define NETHERNET_TRANSPORT_TURN_TURN_CLIENT_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Opaque client. */
typedef struct nethernet_turn_client nethernet_turn_client;

/** @brief Most requests in flight at once; further requests wait for the next poll. */
#define NETHERNET_TURN_TRANSACTION_LIMIT 32u

/** @brief Transmissions of a request before it counts as lost. */
#define NETHERNET_TURN_TRANSMISSIONS 5u

/** @brief First retransmission delay; it doubles with every transmission. */
#define NETHERNET_TURN_RETRANSMIT_MS 500u

/** @brief Wait for a response over a stream, where requests are not retransmitted (RFC 8489, Ti). */
#define NETHERNET_TURN_STREAM_TIMEOUT_MS 39500u

/** @brief Interval between passes over the peers that refresh or forget them. */
#define NETHERNET_TURN_MAINTENANCE_MS 15000u

/** @brief A peer without traffic for this long is no longer refreshed. */
#define NETHERNET_TURN_PEER_IDLE_MS 120000u

/** @brief Wait before a peer that failed or was refused is asked for again. */
#define NETHERNET_TURN_PEER_RETRY_MS 30000u

/** @brief Largest datagram relayed. */
#define NETHERNET_TURN_DATAGRAM_LIMIT 2048u

/** @brief Progress of the allocation. */
typedef enum nethernet_turn_client_state {
    NETHERNET_TURN_CLIENT_IDLE = 0,   /**< Not started. */
    NETHERNET_TURN_CLIENT_ALLOCATING, /**< Allocate request in flight. */
    NETHERNET_TURN_CLIENT_READY,      /**< The relayed address is usable. */
    NETHERNET_TURN_CLIENT_FAILED,     /**< The allocation was refused, timed out or lost; nothing more happens. */
    NETHERNET_TURN_CLIENT_CLOSED,     /**< Released by nethernet_turn_client_close(). */
} nethernet_turn_client_state;

/** @brief Callbacks; they must not destroy the client. */
typedef struct nethernet_turn_client_callbacks {
    /**
     * @brief Transmits a datagram to the server.
     *
     * @param context Value of this structure.
     * @param data    Bytes, valid during the call.
     * @param size    Size.
     */
    void (*send)(void *context, const uint8_t *data, size_t size);

    /**
     * @brief The state changed.
     *
     * @param context Value of this structure.
     * @param state   New state.
     * @param reason  NETHERNET_STATUS_OK when ready; for NETHERNET_TURN_CLIENT_FAILED NETHERNET_STATUS_AUTH_FAILED,
     *                NETHERNET_STATUS_TIMED_OUT, NETHERNET_STATUS_LIMIT_REACHED, NETHERNET_STATUS_CONNECTION_REFUSED or
     *                NETHERNET_STATUS_CLOSED when an established allocation was lost.
     */
    void (*on_state)(void *context, nethernet_turn_client_state state, nethernet_status reason);

    /**
     * @brief A peer sent a datagram to the relayed address.
     *
     * @param context Value of this structure.
     * @param peer    Peer address.
     * @param data    Datagram, valid during the call.
     * @param size    Size.
     */
    void (*on_data)(void *context, const nethernet_address *peer, const uint8_t *data, size_t size);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_turn_client_callbacks;

/**
 * @brief Creates an idle client.
 *
 * @param allocator  Provider; must outlive the client.
 * @param username   Terminated user name of the long-term credentials.
 * @param password   Terminated password.
 * @param callbacks  Callbacks; copied.
 * @param out_client Receives the client, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_turn_client_create(const nethernet_allocator *allocator, const char *username,
                                              const char *password, const nethernet_turn_client_callbacks *callbacks,
                                              nethernet_turn_client **out_client);

/**
 * @brief Erases the credentials and frees the client without telling the server.
 *
 * @param client Client; null is ignored.
 */
void nethernet_turn_client_destroy(nethernet_turn_client *client);

/**
 * @brief Declares that the server is reached over TCP or TLS; call it before nethernet_turn_client_start().
 *
 * Requests are then sent once and ChannelData is padded to a multiple of four bytes.
 *
 * @param client Client.
 */
void nethernet_turn_client_use_stream(nethernet_turn_client *client);

/**
 * @brief Sends the first Allocate request.
 *
 * @param client Idle client.
 * @param now_ms Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_turn_client_start(nethernet_turn_client *client, uint64_t now_ms);

/**
 * @brief Asks the server to release a ready allocation, without waiting for the answer, and stops the client.
 *
 * @param client Client.
 * @param now_ms Current time.
 */
void nethernet_turn_client_close(nethernet_turn_client *client, uint64_t now_ms);

/**
 * @brief Processes a datagram that came from the server.
 *
 * @param client Client.
 * @param data   Datagram.
 * @param size   Size.
 * @param now_ms Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, or NETHERNET_STATUS_IDENTITY_REJECTED for a response whose
 *         integrity does not match; rejected datagrams change nothing.
 */
nethernet_status nethernet_turn_client_receive(nethernet_turn_client *client, const uint8_t *data, size_t size,
                                               uint64_t now_ms);

/**
 * @brief Relays a datagram to a peer, installing a channel binding or a permission for the peer first when needed;
 * datagrams sent before the server confirms it may be dropped by the server.
 *
 * @param client Ready client.
 * @param peer   Peer address.
 * @param data   Datagram.
 * @param size   Size; at most NETHERNET_TURN_DATAGRAM_LIMIT.
 * @param now_ms Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE before the allocation is ready,
 *         NETHERNET_STATUS_MESSAGE_TOO_LARGE, NETHERNET_STATUS_LIMIT_REACHED when the peer table is full or
 *         NETHERNET_STATUS_UNREACHABLE when the server refused the peer.
 */
nethernet_status nethernet_turn_client_send(nethernet_turn_client *client, const nethernet_address *peer,
                                            const uint8_t *data, size_t size, uint64_t now_ms);

/**
 * @brief Sends the retransmissions, refreshes and peer requests that are due.
 *
 * @param client Client.
 * @param now_ms Current time.
 * @return Time of the next call, or UINT64_MAX when nothing is scheduled.
 */
uint64_t nethernet_turn_client_poll(nethernet_turn_client *client, uint64_t now_ms);

/** @brief Returns the state. */
nethernet_turn_client_state nethernet_turn_client_state_of(const nethernet_turn_client *client);

/**
 * @brief Returns the relayed address.
 *
 * @param client Client.
 * @return Address, or null unless ready.
 */
const nethernet_address *nethernet_turn_client_relayed(const nethernet_turn_client *client);

/** @brief Returns the number of peers followed. */
size_t nethernet_turn_client_peer_count(const nethernet_turn_client *client);

#endif /* NETHERNET_TRANSPORT_TURN_TURN_CLIENT_H */
