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
 * @file route_table.h
 * @brief Intrusive hash table from short byte keys to owners, used to route datagrams to sessions.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CORE_MEMORY_ROUTE_TABLE_H
#define NETHERNET_CORE_MEMORY_ROUTE_TABLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

#define NETHERNET_ROUTE_KEY_LIMIT 32u /**< Longest key. */

/** @brief Entry embedded in its owner; the owner keeps it alive while it is inserted. */
typedef struct nethernet_route_node {
    struct nethernet_route_node *next;      /**< Next entry of the bucket. */
    uint32_t hash;                          /**< Hash of the key. */
    uint8_t key_size;                       /**< Key size. */
    bool inserted;                          /**< The entry is in a table. */
    uint8_t key[NETHERNET_ROUTE_KEY_LIMIT]; /**< Key bytes. */
    void *owner;                            /**< Value returned by lookups. */
} nethernet_route_node;

/** @brief Table with a power-of-two bucket count that doubles as it fills and halves when less than an eighth full. */
typedef struct nethernet_route_table {
    const nethernet_allocator *allocator; /**< Provider of the buckets. */
    nethernet_route_node **buckets;       /**< Bucket heads. */
    size_t bucket_count;                  /**< Number of buckets; zero before the first insertion. */
    size_t count;                         /**< Entries inserted. */
} nethernet_route_table;

/**
 * @brief Prepares an empty table.
 *
 * @param table     Table.
 * @param allocator Provider of the buckets; must outlive the table.
 */
void nethernet_route_table_init(nethernet_route_table *table, const nethernet_allocator *allocator);

/** @brief Frees the buckets; inserted entries are forgotten. */
void nethernet_route_table_release(nethernet_route_table *table);

/**
 * @brief Sets the key and owner of a node that is not inserted.
 *
 * @param node  Node.
 * @param key   Key bytes.
 * @param size  Key size; at most NETHERNET_ROUTE_KEY_LIMIT.
 * @param owner Value returned by lookups.
 * @return False when the key is too long.
 */
bool nethernet_route_node_set(nethernet_route_node *node, const void *key, size_t size, void *owner);

/**
 * @brief Inserts a node; an existing entry with the same key is replaced.
 *
 * @param table Table.
 * @param node  Node prepared with nethernet_route_node_set().
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_route_table_insert(nethernet_route_table *table, nethernet_route_node *node);

/** @brief Removes a node; nodes that are not inserted are ignored. */
void nethernet_route_table_remove(nethernet_route_table *table, nethernet_route_node *node);

/**
 * @brief Finds the owner of a key.
 *
 * @param table Table.
 * @param key   Key bytes.
 * @param size  Key size.
 * @return Owner, or null.
 */
void *nethernet_route_table_find(const nethernet_route_table *table, const void *key, size_t size);

#endif /* NETHERNET_CORE_MEMORY_ROUTE_TABLE_H */
