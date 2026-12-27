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
 * @file sctp_outbound_queue.h
 * @brief Outgoing user data: fragmentation, TSN assignment, acknowledgement, retransmission and abandonment.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_OUTBOUND_QUEUE_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_OUTBOUND_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "transport/sctp/sctp_forward_tsn_chunk.h"
#include "transport/sctp/sctp_sack_chunk.h"
#include "transport/sctp/sctp_stream_table.h"

/** @brief Value of max_retransmissions for fully reliable messages. */
#define NETHERNET_SCTP_UNLIMITED_RETRANSMISSIONS UINT16_MAX

/** @brief Value of expires_ms for messages without a lifetime. */
#define NETHERNET_SCTP_NO_EXPIRY UINT64_MAX

/** @brief Transmission state of a chunk. */
typedef enum nethernet_sctp_chunk_state {
    NETHERNET_SCTP_CHUNK_PENDING = 0, /**< Never sent. */
    NETHERNET_SCTP_CHUNK_IN_FLIGHT,   /**< Sent and not acknowledged. */
    NETHERNET_SCTP_CHUNK_RETRANSMIT,  /**< Waiting to be sent again. */
    NETHERNET_SCTP_CHUNK_GAP_ACKED,   /**< Reported by a gap block. */
    NETHERNET_SCTP_CHUNK_ABANDONED,   /**< Given up by partial reliability. */
} nethernet_sctp_chunk_state;

/** @brief One fragment of a user message, with its payload stored inline. */
typedef struct nethernet_sctp_outbound_chunk {
    struct nethernet_sctp_outbound_chunk *previous; /**< Lower TSN. */
    struct nethernet_sctp_outbound_chunk *next;     /**< Higher TSN. */
    uint64_t sent_ms;                               /**< Time of the last transmission. */
    uint64_t expires_ms;                            /**< Abandon time, or NETHERNET_SCTP_NO_EXPIRY. */
    uint32_t tsn;                                   /**< Assigned TSN. */
    uint32_t ppid;                                  /**< Payload protocol identifier. */
    uint16_t stream;                                /**< Stream identifier. */
    uint16_t ssn;                                   /**< Stream sequence number. */
    uint16_t max_retransmissions;                   /**< Retransmissions allowed. */
    uint16_t transmissions;                         /**< Times sent. */
    uint8_t flags;                                  /**< DATA chunk flags. */
    uint8_t state;                                  /**< A nethernet_sctp_chunk_state value. */
    uint8_t misses;                                 /**< Miss indications for fast retransmit. */
    bool fast_retransmitted;                        /**< Fast retransmit happened once already. */
    size_t size;                                    /**< Payload size. */
    uint8_t data[];                                 /**< Payload. */
} nethernet_sctp_outbound_chunk;

/** @brief Piece of a message gathered from several buffers. */
typedef struct nethernet_sctp_payload_part {
    const void *data; /**< Bytes; may be null when @c size is zero. */
    size_t size;      /**< Number of bytes. */
} nethernet_sctp_payload_part;

/** @brief Message accepted by nethernet_sctp_outbound_queue_enqueue(). */
typedef struct nethernet_sctp_outbound_message {
    uint16_t stream;                          /**< Stream identifier. */
    uint32_t ppid;                            /**< Payload protocol identifier. */
    bool unordered;                           /**< Deliver without ordering. */
    uint16_t max_retransmissions;             /**< Retransmissions before abandoning. */
    uint64_t expires_ms;                      /**< Abandon time, or NETHERNET_SCTP_NO_EXPIRY. */
    const nethernet_sctp_payload_part *parts; /**< Payload pieces in order. */
    size_t part_count;                        /**< Number of pieces. */
    size_t size;                              /**< Total payload size; not zero. */
} nethernet_sctp_outbound_message;

/** @brief What one SACK changed. */
typedef struct nethernet_sctp_ack_result {
    size_t acked_bytes;       /**< Payload newly acknowledged. */
    uint64_t rtt_ms;          /**< Round trip sample, or UINT64_MAX. */
    bool cumulative_advanced; /**< The cumulative TSN moved forward. */
    bool fast_retransmit;     /**< Chunks were marked for fast retransmit. */
} nethernet_sctp_ack_result;

/** @brief Queue state. */
typedef struct nethernet_sctp_outbound_queue {
    const nethernet_allocator *allocator;        /**< Provider of chunks. */
    nethernet_sctp_outbound_chunk *head;         /**< Lowest TSN not covered by the cumulative acknowledgement. */
    nethernet_sctp_outbound_chunk *tail;         /**< Highest TSN. */
    nethernet_sctp_outbound_chunk *next_pending; /**< First chunk never sent, or null. */
    uint32_t next_tsn;                           /**< TSN of the next fragment. */
    uint32_t cumulative_ack;                     /**< Cumulative TSN acknowledged by the peer. */
    uint32_t advanced_ack;                       /**< Advanced peer acknowledgement point (RFC 3758). */
    size_t limit;                                /**< Largest @c buffered_bytes. */
    size_t buffered_bytes;                       /**< Payload held. */
    size_t flight_bytes;                         /**< Payload in flight. */
    size_t retransmit_count;                     /**< Chunks waiting for retransmission. */
    size_t expiring_count;                       /**< Chunks with a lifetime that were not abandoned. */
    nethernet_sctp_stream_table outgoing;        /**< Next stream sequence number per ordered stream. */
} nethernet_sctp_outbound_queue;

/**
 * @brief Prepares an empty queue.
 *
 * @param queue       Queue.
 * @param allocator   Provider; must outlive the queue.
 * @param initial_tsn First TSN to assign.
 * @param limit       Largest payload held at once.
 */
void nethernet_sctp_outbound_queue_init(nethernet_sctp_outbound_queue *queue, const nethernet_allocator *allocator,
                                        uint32_t initial_tsn, size_t limit);

/** @brief Frees every chunk and the stream table. */
void nethernet_sctp_outbound_queue_release(nethernet_sctp_outbound_queue *queue);

/**
 * @brief Splits a message into fragments of at most @p fragment_limit bytes and queues them.
 *
 * @param queue          Queue.
 * @param message        Message; its payload is copied from the pieces.
 * @param fragment_limit Largest fragment.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_WOULD_BLOCK when the limit would be exceeded,
 *         NETHERNET_STATUS_INVALID_ARGUMENT for an empty message or a zero fragment limit,
 *         NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_LIMIT_REACHED.
 */
nethernet_status nethernet_sctp_outbound_queue_enqueue(nethernet_sctp_outbound_queue *queue,
                                                       const nethernet_sctp_outbound_message *message,
                                                       size_t fragment_limit);

/** @brief Returns the first chunk waiting for retransmission, or null. */
nethernet_sctp_outbound_chunk *nethernet_sctp_outbound_queue_next_retransmission(
    const nethernet_sctp_outbound_queue *queue);

/** @brief Returns the first chunk never sent, skipping abandoned ones, or null. */
nethernet_sctp_outbound_chunk *nethernet_sctp_outbound_queue_next_pending(nethernet_sctp_outbound_queue *queue);

/**
 * @brief Records a transmission of a chunk returned by one of the two functions above.
 *
 * @param queue  Queue.
 * @param chunk  Chunk sent.
 * @param now_ms Current time.
 */
void nethernet_sctp_outbound_queue_mark_sent(nethernet_sctp_outbound_queue *queue, nethernet_sctp_outbound_chunk *chunk,
                                             uint64_t now_ms);

/**
 * @brief Applies a SACK.
 *
 * @param queue  Queue.
 * @param sack   Decoded SACK.
 * @param now_ms Current time.
 * @param out    Receives what changed.
 * @return False when the SACK was ignored: it is older than the current cumulative acknowledgement, or it acknowledges
 *         chunks that were never sent.
 */
bool nethernet_sctp_outbound_queue_acknowledge(nethernet_sctp_outbound_queue *queue,
                                               const nethernet_sctp_sack_chunk *sack, uint64_t now_ms,
                                               nethernet_sctp_ack_result *out);

/**
 * @brief Marks every chunk in flight for retransmission after a T3-rtx expiry.
 *
 * When nothing is in flight but the cumulative acknowledgement is stuck behind gap-acknowledged chunks, the
 * lowest one is marked so the peer can recover from reneging.
 *
 * @param queue Queue.
 */
void nethernet_sctp_outbound_queue_retransmit_all(nethernet_sctp_outbound_queue *queue);

/**
 * @brief Abandons the messages whose lifetime ended.
 *
 * @param queue  Queue.
 * @param now_ms Current time.
 */
void nethernet_sctp_outbound_queue_expire(nethernet_sctp_outbound_queue *queue, uint64_t now_ms);

/**
 * @brief Moves the advanced acknowledgement point over abandoned chunks and describes the FORWARD TSN to send.
 *
 * @param queue Queue.
 * @param out   Receives the chunk when one is needed.
 * @return True when a FORWARD TSN must be sent.
 */
bool nethernet_sctp_outbound_queue_forward_tsn(nethernet_sctp_outbound_queue *queue,
                                               nethernet_sctp_forward_tsn_chunk *out);

/** @brief Returns true when sent chunks are not yet covered by the cumulative acknowledgement. */
bool nethernet_sctp_outbound_queue_has_outstanding(const nethernet_sctp_outbound_queue *queue);

/** @brief Returns the last TSN assigned. */
uint32_t nethernet_sctp_outbound_queue_last_tsn(const nethernet_sctp_outbound_queue *queue);

/** @brief Returns the highest TSN sent at least once, or the cumulative acknowledgement. */
uint32_t nethernet_sctp_outbound_queue_highest_sent(const nethernet_sctp_outbound_queue *queue);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_OUTBOUND_QUEUE_H */
