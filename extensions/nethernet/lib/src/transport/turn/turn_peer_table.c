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
 * @file turn_peer_table.c
 * @brief Peers of a TURN allocation.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/turn/turn_peer_table.h"

#include <stdalign.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "transport/turn/turn_constants.h"

enum { peer_key_size = 19 };

static void peer_address_key(const nethernet_address *address, uint8_t key[peer_key_size])
{
    key[0] = (uint8_t)address->family;
    key[1] = (uint8_t)(address->port >> 8);
    key[2] = (uint8_t)address->port;
    memset(key + 3, 0, 16);
    memcpy(key + 3, address->ip, address->family == NETHERNET_ADDRESS_IPV4 ? 4 : 16);
}

void nethernet_turn_peer_table_init(nethernet_turn_peer_table *table, const nethernet_allocator *allocator)
{
    memset(table, 0, sizeof(*table));
    table->allocator = allocator;
    table->next_channel = NETHERNET_TURN_CHANNEL_FIRST;
    nethernet_route_table_init(&table->by_address, allocator);
    nethernet_route_table_init(&table->by_channel, allocator);
}

void nethernet_turn_peer_table_release(nethernet_turn_peer_table *table)
{
    nethernet_route_table_release(&table->by_address);
    nethernet_route_table_release(&table->by_channel);
    nethernet_turn_peer *peer = table->first;

    while (peer != NULL) {
        nethernet_turn_peer *next = peer->next;
        nethernet_release(table->allocator, peer, sizeof(*peer));
        peer = next;
    }

    if (table->channel_free_s != NULL) {
        nethernet_release(table->allocator, table->channel_free_s, NETHERNET_TURN_CHANNEL_COUNT * sizeof(uint32_t));
    }

    table->first = NULL;
    table->count = 0;
    table->channel_free_s = NULL;
}

nethernet_turn_peer *nethernet_turn_peer_table_find(const nethernet_turn_peer_table *table,
                                                    const nethernet_address *address)
{
    uint8_t key[peer_key_size];
    peer_address_key(address, key);

    return nethernet_route_table_find(&table->by_address, key, sizeof(key));
}

nethernet_turn_peer *nethernet_turn_peer_table_find_channel(const nethernet_turn_peer_table *table,
                                                            const uint16_t channel)
{
    const uint8_t key[2] = {(uint8_t)(channel >> 8), (uint8_t)channel};

    return nethernet_route_table_find(&table->by_channel, key, sizeof(key));
}

nethernet_turn_peer *nethernet_turn_peer_table_add(nethernet_turn_peer_table *table, const nethernet_address *address,
                                                   const uint64_t now_ms)
{
    if (table->count >= NETHERNET_TURN_PEER_LIMIT) {
        return NULL;
    }

    nethernet_turn_peer *peer = nethernet_allocate_zeroed(table->allocator, sizeof(*peer),
                                                          alignof(nethernet_turn_peer));

    if (peer == NULL) {
        return NULL;
    }

    uint8_t key[peer_key_size];
    peer_address_key(address, key);
    peer->address = *address;
    peer->due_ms = now_ms;
    peer->last_used_ms = now_ms;
    (void)nethernet_route_node_set(&peer->address_node, key, sizeof(key), peer);

    if (nethernet_route_table_insert(&table->by_address, &peer->address_node) != NETHERNET_STATUS_OK) {
        nethernet_release(table->allocator, peer, sizeof(*peer));

        return NULL;
    }

    peer->next = table->first;

    if (table->first != NULL) {
        table->first->previous = peer;
    }

    table->first = peer;
    table->count++;

    return peer;
}

bool nethernet_turn_peer_table_assign_channel(nethernet_turn_peer_table *table, nethernet_turn_peer *peer,
                                              const uint64_t now_ms)
{
    const uint32_t now_s = (uint32_t)(now_ms / 1000u);

    if (table->channel_free_s == NULL) {
        table->channel_free_s = nethernet_allocate_zeroed(table->allocator,
                                                          NETHERNET_TURN_CHANNEL_COUNT * sizeof(uint32_t),
                                                          alignof(uint32_t));

        if (table->channel_free_s == NULL) {
            return false;
        }
    }

    for (uint32_t tried = 0; tried < NETHERNET_TURN_CHANNEL_COUNT; ++tried) {
        const uint16_t channel = table->next_channel;
        table->next_channel =
            channel == NETHERNET_TURN_CHANNEL_LAST ? (uint16_t)NETHERNET_TURN_CHANNEL_FIRST : (uint16_t)(channel + 1u);
        const bool waiting = table->channel_free_s[channel - NETHERNET_TURN_CHANNEL_FIRST] > now_s;

        if (waiting || nethernet_turn_peer_table_find_channel(table, channel) != NULL) {
            continue;
        }

        const uint8_t key[2] = {(uint8_t)(channel >> 8), (uint8_t)channel};
        (void)nethernet_route_node_set(&peer->channel_node, key, sizeof(key), peer);

        if (nethernet_route_table_insert(&table->by_channel, &peer->channel_node) != NETHERNET_STATUS_OK) {
            return false;
        }

        peer->channel = channel;

        return true;
    }

    return false;
}

void nethernet_turn_peer_table_release_channel(nethernet_turn_peer_table *table, nethernet_turn_peer *peer,
                                               const uint64_t now_ms)
{
    if (peer->channel == 0) {
        return;
    }

    const uint32_t free_s = (uint32_t)(now_ms / 1000u) + NETHERNET_TURN_CHANNEL_LIFETIME_S +
                            NETHERNET_TURN_CHANNEL_REUSE_S;
    table->channel_free_s[peer->channel - NETHERNET_TURN_CHANNEL_FIRST] = free_s;

    nethernet_route_table_remove(&table->by_channel, &peer->channel_node);
    peer->channel = 0;
}

void nethernet_turn_peer_table_remove(nethernet_turn_peer_table *table, nethernet_turn_peer *peer,
                                      const uint64_t now_ms)
{
    if (peer->installed || peer->pending) {
        nethernet_turn_peer_table_release_channel(table, peer, now_ms);
    } else if (peer->channel != 0) {
        nethernet_route_table_remove(&table->by_channel, &peer->channel_node);
    }

    nethernet_route_table_remove(&table->by_address, &peer->address_node);

    if (peer->previous != NULL) {
        peer->previous->next = peer->next;
    } else {
        table->first = peer->next;
    }

    if (peer->next != NULL) {
        peer->next->previous = peer->previous;
    }

    table->count--;
    nethernet_release(table->allocator, peer, sizeof(*peer));
}
