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
 * @file turn_peer_table.h
 * @brief Peers of a TURN allocation: permission or channel binding state per peer address and the channel numbers.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_TURN_TURN_PEER_TABLE_H
#define NETHERNET_TRANSPORT_TURN_TURN_PEER_TABLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "core/memory/route_table.h"

/** @brief Most peers followed per allocation; further peers are refused. */
#define NETHERNET_TURN_PEER_LIMIT 8192u

/** @brief What the server allows for a peer. */
typedef enum nethernet_turn_peer_state {
    NETHERNET_TURN_PEER_NEW = 0,   /**< Nothing installed yet; a request is due. */
    NETHERNET_TURN_PEER_PERMITTED, /**< A permission is installed; data travels in indications. */
    NETHERNET_TURN_PEER_BOUND,     /**< A channel is bound; data travels in ChannelData. */
    NETHERNET_TURN_PEER_REFUSED,   /**< The server refused the peer; retried later. */
} nethernet_turn_peer_state;

/** @brief One peer; owned by the table. */
typedef struct nethernet_turn_peer {
    nethernet_route_node address_node;    /**< Entry by address. */
    nethernet_route_node channel_node;    /**< Entry by channel number while one is assigned. */
    struct nethernet_turn_peer *previous; /**< Previous peer of the table. */
    struct nethernet_turn_peer *next;     /**< Next peer of the table. */
    nethernet_address address;            /**< Peer transport address. */
    nethernet_turn_peer_state state;      /**< What is installed. */
    uint16_t channel;                     /**< Assigned channel number, or zero. */
    bool installed;                       /**< The server holds a permission or binding that must be refreshed. */
    bool pending;                         /**< A request for the peer is in flight. */
    bool without_channel;                 /**< The server refused a channel; permissions are used instead. */
    uint64_t due_ms;                      /**< When the next request for the peer is due. */
    uint64_t last_used_ms;                /**< Last datagram sent to or received from the peer. */
} nethernet_turn_peer;

/** @brief Table. Not synchronized. */
typedef struct nethernet_turn_peer_table {
    const nethernet_allocator *allocator; /**< Provider of the peers. */
    nethernet_route_table by_address;     /**< Peers by address. */
    nethernet_route_table by_channel;     /**< Peers by channel number. */
    nethernet_turn_peer *first;           /**< First peer. */
    size_t count;                         /**< Peers. */
    uint32_t *channel_free_s;             /**< Per channel number, the second from which it may be bound again. */
    uint16_t next_channel;                /**< Channel number examined first by the next assignment. */
} nethernet_turn_peer_table;

/**
 * @brief Prepares an empty table.
 *
 * @param table     Table.
 * @param allocator Provider; must outlive the table.
 */
void nethernet_turn_peer_table_init(nethernet_turn_peer_table *table, const nethernet_allocator *allocator);

/** @brief Frees every peer and the channel bookkeeping. */
void nethernet_turn_peer_table_release(nethernet_turn_peer_table *table);

/**
 * @brief Finds a peer by address.
 *
 * @param table   Table.
 * @param address Peer address.
 * @return Peer, or null.
 */
nethernet_turn_peer *nethernet_turn_peer_table_find(const nethernet_turn_peer_table *table,
                                                    const nethernet_address *address);

/**
 * @brief Finds a peer by its channel number.
 *
 * @param table   Table.
 * @param channel Channel number.
 * @return Peer, or null.
 */
nethernet_turn_peer *nethernet_turn_peer_table_find_channel(const nethernet_turn_peer_table *table, uint16_t channel);

/**
 * @brief Adds a peer in NETHERNET_TURN_PEER_NEW, due at once.
 *
 * @param table   Table.
 * @param address Peer address.
 * @param now_ms  Current time.
 * @return Peer, or null at NETHERNET_TURN_PEER_LIMIT or without memory.
 */
nethernet_turn_peer *nethernet_turn_peer_table_add(nethernet_turn_peer_table *table, const nethernet_address *address,
                                                   uint64_t now_ms);

/**
 * @brief Assigns a channel number that no peer holds and whose reuse wait has passed.
 *
 * @param table  Table.
 * @param peer   Peer without a channel.
 * @param now_ms Current time.
 * @return True when a number was assigned; false when none is free or the bookkeeping cannot be reserved.
 */
bool nethernet_turn_peer_table_assign_channel(nethernet_turn_peer_table *table, nethernet_turn_peer *peer,
                                              uint64_t now_ms);

/**
 * @brief Takes the channel number from a peer; the number waits NETHERNET_TURN_CHANNEL_REUSE_S after the binding
 * expires at the server before another peer may hold it.
 *
 * @param table  Table.
 * @param peer   Peer.
 * @param now_ms Current time.
 */
void nethernet_turn_peer_table_release_channel(nethernet_turn_peer_table *table, nethernet_turn_peer *peer,
                                               uint64_t now_ms);

/**
 * @brief Removes and frees a peer.
 *
 * @param table  Table.
 * @param peer   Peer.
 * @param now_ms Current time.
 */
void nethernet_turn_peer_table_remove(nethernet_turn_peer_table *table, nethernet_turn_peer *peer, uint64_t now_ms);

#endif /* NETHERNET_TRANSPORT_TURN_TURN_PEER_TABLE_H */
