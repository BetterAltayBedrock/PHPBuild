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
 * @file sctp_reassembly.h
 * @brief Rebuilds user messages from received DATA chunks and delivers them in stream order.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_REASSEMBLY_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_REASSEMBLY_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "transport/sctp/sctp_data_chunk.h"
#include "transport/sctp/sctp_forward_tsn_chunk.h"
#include "transport/sctp/sctp_stream_table.h"

/**
 * @brief Receives a complete message; the bytes are valid during the call only.
 *
 * @param context Value given to nethernet_sctp_reassembly_init().
 * @param stream  Stream identifier.
 * @param ppid    Payload protocol identifier.
 * @param data    Message bytes.
 * @param size    Message size.
 */
typedef void (*nethernet_sctp_deliver_function)(void *context, uint16_t stream, uint32_t ppid, const uint8_t *data,
                                                size_t size);

typedef struct nethernet_sctp_fragment nethernet_sctp_fragment;

/** @brief Fragments held out of order, and the most fragments of the one message being received in order. */
#define NETHERNET_SCTP_REASSEMBLY_FRAGMENT_LIMIT 4096u

/** @brief Reassembly state of one association. */
typedef struct nethernet_sctp_reassembly {
    const nethernet_allocator *allocator;    /**< Provider of fragments and joined messages. */
    nethernet_sctp_fragment *head;           /**< Held fragments sorted by TSN. */
    nethernet_sctp_fragment *tail;           /**< Last held fragment. */
    size_t buffered_bytes;                   /**< Memory of the held fragments, see nethernet_sctp_reassembly_cost(). */
    size_t fragment_count;                   /**< Fragments held. */
    size_t ordered_begin_count;              /**< Held first fragments of ordered messages. */
    nethernet_sctp_stream_table expected;    /**< Next stream sequence number per ordered stream. */
    nethernet_sctp_deliver_function deliver; /**< Message consumer. */
    void *context;                           /**< Argument of @c deliver. */
} nethernet_sctp_reassembly;

/**
 * @brief Prepares an empty reassembly.
 *
 * @param reassembly Reassembly.
 * @param allocator  Provider; must outlive the reassembly.
 * @param deliver    Message consumer.
 * @param context    Argument of @p deliver.
 */
void nethernet_sctp_reassembly_init(nethernet_sctp_reassembly *reassembly, const nethernet_allocator *allocator,
                                    nethernet_sctp_deliver_function deliver, void *context);

/** @brief Frees every held fragment and the stream table. */
void nethernet_sctp_reassembly_release(nethernet_sctp_reassembly *reassembly);

/**
 * @brief Returns the memory that holding a chunk takes, its bookkeeping included.
 *
 * @param size User bytes of the chunk.
 */
size_t nethernet_sctp_reassembly_cost(size_t size);

/**
 * @brief Accepts a new DATA chunk and delivers every message it completes.
 *
 * The chunk must not have been inserted before; the receive tracker filters duplicates.
 *
 * @param reassembly Reassembly.
 * @param chunk      Decoded chunk; its bytes are copied when they must be held.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_LIMIT_REACHED.
 */
nethernet_status nethernet_sctp_reassembly_insert(nethernet_sctp_reassembly *reassembly,
                                                  const nethernet_sctp_data_chunk *chunk);

/**
 * @brief Applies a FORWARD TSN: drops abandoned fragments and skips the abandoned ordered messages.
 *
 * @param reassembly Reassembly.
 * @param forward    Decoded FORWARD TSN.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_LIMIT_REACHED.
 */
nethernet_status nethernet_sctp_reassembly_skip(nethernet_sctp_reassembly *reassembly,
                                                const nethernet_sctp_forward_tsn_chunk *forward);

/**
 * @brief Restarts the incoming sequence numbers of a stream after a peer reset.
 *
 * @param reassembly Reassembly.
 * @param stream     Stream identifier.
 */
void nethernet_sctp_reassembly_reset_stream(nethernet_sctp_reassembly *reassembly, uint16_t stream);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_REASSEMBLY_H */
