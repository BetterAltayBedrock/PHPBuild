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
 * @file sctp_stream_table.h
 * @brief Sparse table of per-stream sequence numbers, sized by the streams actually used.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_STREAM_TABLE_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_STREAM_TABLE_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/** @brief Streams one table tracks; data channels of a session stay far below. */
#define NETHERNET_SCTP_STREAM_TABLE_LIMIT 1024u

/** @brief Sequence number of one stream. */
typedef struct nethernet_sctp_stream_entry {
    uint16_t stream; /**< Stream identifier. */
    uint16_t ssn;    /**< Next stream sequence number. */
} nethernet_sctp_stream_entry;

/** @brief Table; streams absent from it are at sequence number zero. */
typedef struct nethernet_sctp_stream_table {
    const nethernet_allocator *allocator; /**< Provider of @c entries. */
    nethernet_sctp_stream_entry *entries; /**< Entries in insertion order. */
    size_t count;                         /**< Entries used. */
    size_t capacity;                      /**< Entries allocated. */
} nethernet_sctp_stream_table;

/**
 * @brief Prepares an empty table.
 *
 * @param table     Table.
 * @param allocator Provider of the entries; must outlive the table.
 */
void nethernet_sctp_stream_table_init(nethernet_sctp_stream_table *table, const nethernet_allocator *allocator);

/** @brief Releases the entries. */
void nethernet_sctp_stream_table_release(nethernet_sctp_stream_table *table);

/**
 * @brief Returns the sequence number of a stream; zero when absent.
 *
 * @param table  Table.
 * @param stream Stream identifier.
 */
uint16_t nethernet_sctp_stream_table_get(const nethernet_sctp_stream_table *table, uint16_t stream);

/**
 * @brief Sets the sequence number of a stream.
 *
 * @param table  Table.
 * @param stream Stream identifier.
 * @param ssn    New sequence number; zero removes the entry.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_LIMIT_REACHED.
 */
nethernet_status nethernet_sctp_stream_table_set(nethernet_sctp_stream_table *table, uint16_t stream, uint16_t ssn);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_STREAM_TABLE_H */
