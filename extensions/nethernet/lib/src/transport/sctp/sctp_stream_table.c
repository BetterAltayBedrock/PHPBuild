/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file sctp_stream_table.c
 * @brief Sparse table of per-stream sequence numbers.
 */

#include "transport/sctp/sctp_stream_table.h"

#include "core/memory/allocation.h"

void nethernet_sctp_stream_table_init(nethernet_sctp_stream_table *table, const nethernet_allocator *allocator)
{
    *table = (nethernet_sctp_stream_table){.allocator = allocator};
}

void nethernet_sctp_stream_table_release(nethernet_sctp_stream_table *table)
{
    if (table->entries != NULL) {
        nethernet_release(table->allocator, table->entries, table->capacity * sizeof(nethernet_sctp_stream_entry));
    }

    nethernet_sctp_stream_table_init(table, table->allocator);
}

static nethernet_sctp_stream_entry *stream_table_find(const nethernet_sctp_stream_table *table, const uint16_t stream)
{
    for (size_t index = 0; index < table->count; ++index) {
        if (table->entries[index].stream == stream) {
            return &table->entries[index];
        }
    }

    return NULL;
}

uint16_t nethernet_sctp_stream_table_get(const nethernet_sctp_stream_table *table, const uint16_t stream)
{
    const nethernet_sctp_stream_entry *entry = stream_table_find(table, stream);

    return entry != NULL ? entry->ssn : 0;
}

static nethernet_status stream_table_grow(nethernet_sctp_stream_table *table)
{
    if (table->capacity == NETHERNET_SCTP_STREAM_TABLE_LIMIT) {
        return NETHERNET_STATUS_LIMIT_REACHED;
    }

    size_t capacity = table->capacity == 0 ? 4 : table->capacity * 2;
    capacity = capacity > NETHERNET_SCTP_STREAM_TABLE_LIMIT ? NETHERNET_SCTP_STREAM_TABLE_LIMIT : capacity;
    nethernet_sctp_stream_entry *entries = nethernet_allocate(table->allocator,
                                                              capacity * sizeof(nethernet_sctp_stream_entry),
                                                              _Alignof(nethernet_sctp_stream_entry));

    if (entries == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    if (table->entries != NULL) {
        memcpy(entries, table->entries, table->count * sizeof(nethernet_sctp_stream_entry));
        nethernet_release(table->allocator, table->entries, table->capacity * sizeof(nethernet_sctp_stream_entry));
    }

    table->entries = entries;
    table->capacity = capacity;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_sctp_stream_table_set(nethernet_sctp_stream_table *table, const uint16_t stream,
                                                 const uint16_t ssn)
{
    nethernet_sctp_stream_entry *entry = stream_table_find(table, stream);

    if (entry != NULL) {
        if (ssn == 0) {
            *entry = table->entries[--table->count];
        } else {
            entry->ssn = ssn;
        }

        return NETHERNET_STATUS_OK;
    }

    if (ssn == 0) {
        return NETHERNET_STATUS_OK;
    }

    if (table->count == table->capacity) {
        const nethernet_status status = stream_table_grow(table);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }
    }

    table->entries[table->count++] = (nethernet_sctp_stream_entry){.stream = stream, .ssn = ssn};

    return NETHERNET_STATUS_OK;
}
