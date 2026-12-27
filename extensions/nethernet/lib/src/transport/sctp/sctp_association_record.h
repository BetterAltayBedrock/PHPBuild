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
 * @file sctp_association_record.h
 * @brief Internal layout of an SCTP association and the functions shared by its source files.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_ASSOCIATION_RECORD_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_ASSOCIATION_RECORD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/timing/timer.h"
#include "transport/sctp/sctp_association.h"
#include "transport/sctp/sctp_congestion.h"
#include "transport/sctp/sctp_outbound_queue.h"
#include "transport/sctp/sctp_packet_reader.h"
#include "transport/sctp/sctp_packet_writer.h"
#include "transport/sctp/sctp_reassembly.h"
#include "transport/sctp/sctp_receive_tracker.h"
#include "transport/sctp/sctp_reconfig_chunk.h"
#include "transport/sctp/sctp_rto.h"

/** @brief Stream reset bookkeeping (RFC 6525). */
typedef struct nethernet_sctp_reconfig_state {
    uint32_t next_request;                                         /**< Sequence number of the next local request. */
    uint32_t peer_expected;                                        /**< Sequence number expected from the peer. */
    uint32_t peer_last_result;                                     /**< Result given to the previous peer request. */
    bool in_flight;                                                /**< A local request awaits its response. */
    bool resend;                                                   /**< The request in flight must be sent again. */
    uint32_t in_flight_last_tsn;                                   /**< Last TSN carried by the request in flight. */
    uint64_t deadline;                                             /**< Retransmission time of the request in flight. */
    size_t in_flight_count;                                        /**< Streams in the request in flight. */
    uint16_t in_flight_streams[NETHERNET_SCTP_RESET_STREAM_LIMIT]; /**< Streams in the request in flight. */
    size_t pending_count;                                          /**< Streams waiting for the next request. */
    uint16_t pending_streams[NETHERNET_SCTP_RESET_STREAM_LIMIT];   /**< Streams waiting for the next request. */
    bool response_pending;                                         /**< A response must be sent. */
    nethernet_sctp_reconfig_response response;                     /**< Response to send. */
} nethernet_sctp_reconfig_state;

/** @brief What the packet being received already caused; it bounds the work and the replies one packet can ask for. */
typedef struct nethernet_sctp_packet_effects {
    unsigned replies; /**< ERROR, HEARTBEAT ACK and repeated COOKIE ACK packets sent. */
    bool sack;        /**< A SACK was handled. */
    bool forward_tsn; /**< A FORWARD TSN was handled. */
} nethernet_sctp_packet_effects;

/** @brief Association. */
struct nethernet_sctp_association {
    const nethernet_allocator *allocator;           /**< Provider of the association and its buffers. */
    const nethernet_hmac_key *cookie_key;           /**< Secret of the state cookies. */
    nethernet_sctp_config config;                   /**< Settings. */
    nethernet_sctp_association_callbacks callbacks; /**< Callbacks. */
    nethernet_sctp_state state;                     /**< Protocol state. */
    bool terminated;                                /**< Closed after having started; ignores every packet. */
    uint64_t now_ms;                                /**< Time of the current call. */
    uint32_t local_tag;                             /**< Tag the peer puts in its packets. */
    uint32_t peer_tag;                              /**< Tag put in outgoing packets. */
    uint32_t local_tsn;                             /**< Initial local TSN. */
    bool peer_known;                                /**< Peer parameters were learned. */
    uint16_t outbound_streams;                      /**< Streams the peer accepts. */
    uint16_t inbound_streams;                       /**< Streams the peer may send on. */
    bool peer_forward_tsn;                          /**< Peer supports partial reliability. */
    bool peer_reconfig;                             /**< Peer supports stream resets. */
    size_t peer_window;                             /**< Remaining receiver window of the peer. */
    uint8_t *echo_cookie;                           /**< Cookie from the INIT ACK, while echoing it. */
    size_t echo_cookie_size;                        /**< Cookie size. */
    uint64_t t1_deadline;                           /**< INIT or COOKIE ECHO retransmission. */
    unsigned t1_attempts;                           /**< Retransmissions of the handshake chunk. */
    uint64_t t2_deadline;                           /**< SHUTDOWN or SHUTDOWN ACK retransmission. */
    uint64_t t3_deadline;                           /**< DATA retransmission. */
    uint64_t sack_deadline;                         /**< Delayed SACK. */
    uint64_t heartbeat_deadline;                    /**< Next heartbeat. */
    bool heartbeat_outstanding;                     /**< A heartbeat awaits its acknowledgement. */
    unsigned errors;                                /**< Consecutive timeouts. */
    bool sack_now;                                  /**< A SACK goes out with the next flush. */
    unsigned unacked_packets;                       /**< DATA packets received since the last SACK. */
    nethernet_sctp_packet_effects packet;           /**< Effects of the packet being received. */
    bool blocked;                                   /**< A send was refused for lack of room. */
    nethernet_sctp_outbound_queue outbound;         /**< Outgoing data. */
    nethernet_sctp_receive_tracker tracker;         /**< Received TSNs. */
    nethernet_sctp_reassembly reassembly;           /**< Incoming messages. */
    nethernet_sctp_rto rto;                         /**< Retransmission timeout. */
    nethernet_sctp_congestion congestion;           /**< Congestion window. */
    nethernet_sctp_reconfig_state reconfig;         /**< Stream resets. */
    nethernet_sctp_receive_counters received;       /**< Counters of the incoming data. */
};

/** @brief Computes the checksum of a built packet and transmits it. */
void nethernet_sctp_association_emit(nethernet_sctp_association *association, nethernet_sctp_packet_writer *writer);

/** @brief Sends a packet holding one chunk. */
void nethernet_sctp_association_send_chunk(nethernet_sctp_association *association, uint32_t tag, uint8_t type,
                                           uint8_t flags, const void *value, size_t size);

/** @brief Counts a reply to the packet being received; returns false when it already caused enough of them. */
bool nethernet_sctp_association_may_reply(nethernet_sctp_association *association);

/** @brief Sends an ERROR chunk with one cause, unless the packet being received already caused enough replies. */
void nethernet_sctp_association_send_error(nethernet_sctp_association *association, uint16_t cause, const void *value,
                                           size_t size);

/** @brief Moves to NETHERNET_SCTP_STATE_CLOSED and reports it with @p reason. */
void nethernet_sctp_association_finish(nethernet_sctp_association *association, nethernet_status reason);

/** @brief Sends ABORT when the peer is known, then finishes with @p reason. */
void nethernet_sctp_association_fail(nethernet_sctp_association *association, nethernet_status reason);

/** @brief Sends the INIT. */
void nethernet_sctp_association_send_init(nethernet_sctp_association *association);

/** @brief Handles an INIT. */
void nethernet_sctp_association_on_init(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk);

/** @brief Handles an INIT ACK. */
void nethernet_sctp_association_on_init_ack(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk);

/** @brief Handles a COOKIE ECHO. */
void nethernet_sctp_association_on_cookie_echo(nethernet_sctp_association *association,
                                               const nethernet_sctp_chunk *chunk);

/** @brief Handles a COOKIE ACK. */
void nethernet_sctp_association_on_cookie_ack(nethernet_sctp_association *association);

/** @brief Retransmits the handshake chunk. */
void nethernet_sctp_association_t1_expired(nethernet_sctp_association *association);

/** @brief Handles a DATA chunk; returns false when the association ended. */
bool nethernet_sctp_association_on_data(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk);

/** @brief Handles a SACK. */
void nethernet_sctp_association_on_sack(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk);

/** @brief Handles a FORWARD TSN; returns false when the association ended. */
bool nethernet_sctp_association_on_forward_tsn(nethernet_sctp_association *association,
                                               const nethernet_sctp_chunk *chunk);

/** @brief Applies a cumulative acknowledgement carried by a SHUTDOWN. */
void nethernet_sctp_association_acknowledge_cumulative(nethernet_sctp_association *association,
                                                       uint32_t cumulative_tsn);

/** @brief Decides on the SACK after a packet and sends what the windows allow. */
void nethernet_sctp_association_after_packet(nethernet_sctp_association *association, bool data_received);

/** @brief Sends control chunks and as much data as the windows allow. */
void nethernet_sctp_association_flush(nethernet_sctp_association *association);

/** @brief Retransmits after a T3-rtx expiry. */
void nethernet_sctp_association_t3_expired(nethernet_sctp_association *association);

/** @brief Handles an ABORT. */
void nethernet_sctp_association_on_abort(nethernet_sctp_association *association);

/** @brief Handles a SHUTDOWN. */
void nethernet_sctp_association_on_shutdown(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk);

/** @brief Handles a SHUTDOWN ACK. */
void nethernet_sctp_association_on_shutdown_ack(nethernet_sctp_association *association);

/** @brief Handles a SHUTDOWN COMPLETE. */
void nethernet_sctp_association_on_shutdown_complete(nethernet_sctp_association *association);

/** @brief Moves a pending shutdown forward once the outgoing data is acknowledged. */
void nethernet_sctp_association_progress_shutdown(nethernet_sctp_association *association, bool data_received);

/** @brief Retransmits the shutdown chunk. */
void nethernet_sctp_association_t2_expired(nethernet_sctp_association *association);

/** @brief Handles a HEARTBEAT. */
void nethernet_sctp_association_on_heartbeat(nethernet_sctp_association *association,
                                             const nethernet_sctp_chunk *chunk);

/** @brief Handles a HEARTBEAT ACK. */
void nethernet_sctp_association_on_heartbeat_ack(nethernet_sctp_association *association,
                                                 const nethernet_sctp_chunk *chunk);

/** @brief Sends a heartbeat when the association is idle. */
void nethernet_sctp_association_heartbeat_expired(nethernet_sctp_association *association);

/** @brief Handles a RE-CONFIG. */
void nethernet_sctp_association_on_reconfig(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk);

/** @brief Appends the pending RE-CONFIG chunk to a packet under construction. */
void nethernet_sctp_association_write_reconfig(nethernet_sctp_association *association,
                                               nethernet_sctp_packet_writer *writer);

/** @brief Schedules the retransmission of the reset request in flight. */
void nethernet_sctp_association_reconfig_expired(nethernet_sctp_association *association);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_ASSOCIATION_RECORD_H */
