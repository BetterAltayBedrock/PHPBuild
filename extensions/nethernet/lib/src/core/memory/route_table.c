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
 * @file route_table.c
 * @brief Intrusive hash table from short byte keys to owners.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/memory/route_table.h"

#include <string.h>

#include "core/memory/allocation.h"

#define ROUTE_MINIMUM_BUCKETS 16u

static uint32_t route_hash(const uint8_t *key, const size_t size)
{
    uint32_t hash = 2166136261u;

    for (size_t index = 0; index < size; ++index) {
        hash = (hash ^ key[index]) * 16777619u;
    }

    return hash;
}

void nethernet_route_table_init(nethernet_route_table *table, const nethernet_allocator *allocator)
{
    *table = (nethernet_route_table){.allocator = allocator};
}

void nethernet_route_table_release(nethernet_route_table *table)
{
    for (size_t index = 0; index < table->bucket_count; ++index) {
        for (nethernet_route_node *node = table->buckets[index]; node != NULL; node = node->next) {
            node->inserted = false;
        }
    }

    if (table->buckets != NULL) {
        nethernet_release(table->allocator, table->buckets, table->bucket_count * sizeof(nethernet_route_node *));
    }

    nethernet_route_table_init(table, table->allocator);
}

bool nethernet_route_node_set(nethernet_route_node *node, const void *key, const size_t size, void *owner)
{
    if (size > NETHERNET_ROUTE_KEY_LIMIT || node->inserted) {
        return false;
    }

    memset(node->key, 0, sizeof(node->key));
    memcpy(node->key, key, size);
    node->key_size = (uint8_t)size;
    node->hash = route_hash(node->key, size);
    node->owner = owner;
    node->next = NULL;

    return true;
}

static nethernet_route_node **route_slot(const nethernet_route_table *table, const uint8_t *key, const size_t size,
                                         const uint32_t hash)
{
    nethernet_route_node **slot = &table->buckets[hash & (table->bucket_count - 1)];

    while (*slot != NULL &&
           ((*slot)->hash != hash || (*slot)->key_size != size || memcmp((*slot)->key, key, size) != 0)) {
        slot = &(*slot)->next;
    }

    return slot;
}

static nethernet_status route_resize(nethernet_route_table *table, const size_t count)
{
    nethernet_route_node **buckets = nethernet_allocate_zeroed(table->allocator, count * sizeof(nethernet_route_node *),
                                                               _Alignof(nethernet_route_node *));

    if (buckets == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    for (size_t index = 0; index < table->bucket_count; ++index) {
        nethernet_route_node *node = table->buckets[index];

        while (node != NULL) {
            nethernet_route_node *next = node->next;
            node->next = buckets[node->hash & (count - 1)];
            buckets[node->hash & (count - 1)] = node;
            node = next;
        }
    }

    if (table->buckets != NULL) {
        nethernet_release(table->allocator, table->buckets, table->bucket_count * sizeof(nethernet_route_node *));
    }

    table->buckets = buckets;
    table->bucket_count = count;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_route_table_insert(nethernet_route_table *table, nethernet_route_node *node)
{
    if (node->inserted) {
        return NETHERNET_STATUS_OK;
    }

    if (table->count >= table->bucket_count) {
        const nethernet_status status =
            route_resize(table, table->bucket_count == 0 ? ROUTE_MINIMUM_BUCKETS : table->bucket_count * 2);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }
    }

    nethernet_route_node **slot = route_slot(table, node->key, node->key_size, node->hash);

    if (*slot != NULL) {
        nethernet_route_node *replaced = *slot;
        node->next = replaced->next;
        replaced->inserted = false;
        replaced->next = NULL;
        --table->count;
    } else {
        node->next = NULL;
    }

    *slot = node;
    node->inserted = true;
    ++table->count;

    return NETHERNET_STATUS_OK;
}

void nethernet_route_table_remove(nethernet_route_table *table, nethernet_route_node *node)
{
    if (!node->inserted) {
        return;
    }

    nethernet_route_node **slot = &table->buckets[node->hash & (table->bucket_count - 1)];

    while (*slot != node) {
        slot = &(*slot)->next;
    }

    *slot = node->next;
    node->next = NULL;
    node->inserted = false;
    --table->count;

    /* Buckets kept for a past peak are returned once the table is mostly empty; a failure keeps them. */
    if (table->bucket_count > ROUTE_MINIMUM_BUCKETS && table->count * 8 < table->bucket_count) {
        (void)route_resize(table, table->bucket_count / 2);
    }
}

void *nethernet_route_table_find(const nethernet_route_table *table, const void *key, const size_t size)
{
    if (table->bucket_count == 0 || size > NETHERNET_ROUTE_KEY_LIMIT) {
        return NULL;
    }

    const nethernet_route_node *node = *route_slot(table, key, size, route_hash(key, size));

    return node != NULL ? node->owner : NULL;
}
