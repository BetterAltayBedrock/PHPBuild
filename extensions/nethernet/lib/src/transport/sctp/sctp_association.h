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
 * @file sctp_association.h
 * @brief SCTP association over DTLS for WebRTC data channels (RFC 8261), driven without I/O.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_ASSOCIATION_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_ASSOCIATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "security/crypto/hmac_key.h"
#include "transport/sctp/sctp_outbound_queue.h"

/** @brief Opaque association. */
typedef struct nethernet_sctp_association nethernet_sctp_association;

/** @brief Stream value passed to on_stream_reset when the peer reset every incoming stream. */
#define NETHERNET_SCTP_ALL_STREAMS UINT16_MAX

/** @brief Association state (RFC 9260 section 4). */
typedef enum nethernet_sctp_state {
    NETHERNET_SCTP_STATE_CLOSED = 0,        /**< Not started, or finished. */
    NETHERNET_SCTP_STATE_COOKIE_WAIT,       /**< INIT sent. */
    NETHERNET_SCTP_STATE_COOKIE_ECHOED,     /**< COOKIE ECHO sent. */
    NETHERNET_SCTP_STATE_ESTABLISHED,       /**< Data flows both ways. */
    NETHERNET_SCTP_STATE_SHUTDOWN_PENDING,  /**< Local close waiting for outstanding data. */
    NETHERNET_SCTP_STATE_SHUTDOWN_SENT,     /**< SHUTDOWN sent. */
    NETHERNET_SCTP_STATE_SHUTDOWN_RECEIVED, /**< Peer close waiting for outstanding data. */
    NETHERNET_SCTP_STATE_SHUTDOWN_ACK_SENT, /**< SHUTDOWN ACK sent. */
} nethernet_sctp_state;

/** @brief Association settings. */
typedef struct nethernet_sctp_config {
    bool initiate;               /**< Send the INIT; the DTLS client initiates, simultaneous INITs are handled. */
    size_t send_buffer_limit;    /**< Largest payload queued for sending. */
    size_t receive_buffer_limit; /**< Memory for the data held out of order; announced as the receiver window. */
    size_t max_message_size;     /**< Largest message that can be sent. */
    size_t max_incoming_size;    /**< Largest message the peer was told it can send. */
} nethernet_sctp_config;

/** @brief Reliability of one outgoing message. */
typedef struct nethernet_sctp_send_options {
    bool unordered;               /**< Deliver as soon as it arrives. */
    uint16_t max_retransmissions; /**< Retransmissions before abandoning; UINT16_MAX for none. */
    uint64_t lifetime_ms;         /**< Time before abandoning; zero for no limit. */
} nethernet_sctp_send_options;

/** @brief Callbacks; they must not destroy the association. */
typedef struct nethernet_sctp_association_callbacks {
    /** @brief Transmits one SCTP packet, at most NETHERNET_SCTP_PACKET_LIMIT bytes. */
    void (*send)(void *context, const uint8_t *data, size_t size);

    /** @brief Delivers one message; the bytes are valid during the call only. */
    void (*on_message)(void *context, uint16_t stream, uint32_t ppid, const uint8_t *data, size_t size);

    /**
     * @brief Reports NETHERNET_SCTP_STATE_ESTABLISHED or NETHERNET_SCTP_STATE_CLOSED.
     *
     * @param context Value given with the callbacks.
     * @param state   New state.
     * @param reason  NETHERNET_STATUS_OK for a graceful end; NETHERNET_STATUS_CONNECTION_RESET when the peer aborted or
     *                restarted; NETHERNET_STATUS_TIMED_OUT when retransmissions ran out; otherwise the failure.
     */
    void (*on_state)(void *context, nethernet_sctp_state state, nethernet_status reason);

    /** @brief The peer reset an incoming stream, or NETHERNET_SCTP_ALL_STREAMS. */
    void (*on_stream_reset)(void *context, uint16_t stream);

    /** @brief Room was made in the send buffer after a send returned NETHERNET_STATUS_WOULD_BLOCK. */
    void (*on_writable)(void *context);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_sctp_association_callbacks;

/**
 * @brief Creates an association in NETHERNET_SCTP_STATE_CLOSED.
 *
 * @param allocator       Provider of the association and its buffers; must outlive it.
 * @param cookie_key      Secret authenticating state cookies; must outlive the association.
 * @param config          Settings; copied.
 * @param callbacks       Callbacks; copied.
 * @param out_association Receives the association, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_CRYPTO_FAILURE when no random tag could be drawn.
 */
nethernet_status nethernet_sctp_association_create(const nethernet_allocator *allocator,
                                                   const nethernet_hmac_key *cookie_key,
                                                   const nethernet_sctp_config *config,
                                                   const nethernet_sctp_association_callbacks *callbacks,
                                                   nethernet_sctp_association **out_association);

/**
 * @brief Frees the association without notifying the peer.
 *
 * @param association Association; null is ignored.
 */
void nethernet_sctp_association_destroy(nethernet_sctp_association *association);

/**
 * @brief Starts the handshake; the initiating side sends its INIT.
 *
 * @param association Association.
 * @param now_ms      Current time.
 */
void nethernet_sctp_association_start(nethernet_sctp_association *association, uint64_t now_ms);

/**
 * @brief Processes one packet received over DTLS.
 *
 * @param association Association.
 * @param data        Packet.
 * @param size        Packet size.
 * @param now_ms      Current time.
 */
void nethernet_sctp_association_receive(nethernet_sctp_association *association, const uint8_t *data, size_t size,
                                        uint64_t now_ms);

/**
 * @brief Runs the timers that are due.
 *
 * @param association Association.
 * @param now_ms      Current time.
 * @return Time of the next call, or UINT64_MAX when nothing is scheduled.
 */
uint64_t nethernet_sctp_association_poll(nethernet_sctp_association *association, uint64_t now_ms);

/**
 * @brief Queues one message; it is sent as soon as the association and the windows allow.
 *
 * @param association Association that is not shutting down.
 * @param stream      Stream identifier.
 * @param ppid        Payload protocol identifier.
 * @param data        Message bytes; copied.
 * @param size        Message size, between one and the maximum message size.
 * @param options     Reliability.
 * @param now_ms      Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE, NETHERNET_STATUS_INVALID_ARGUMENT for a stream the peer
 * does
 *         not accept, NETHERNET_STATUS_MESSAGE_TOO_LARGE, NETHERNET_STATUS_WOULD_BLOCK when the send buffer is full, or
 *         NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_sctp_association_send(nethernet_sctp_association *association, uint16_t stream,
                                                 uint32_t ppid, const void *data, size_t size,
                                                 const nethernet_sctp_send_options *options, uint64_t now_ms);

/**
 * @brief Queues one message gathered from several buffers; see nethernet_sctp_association_send().
 *
 * @param association Association that is not shutting down.
 * @param stream      Stream identifier.
 * @param ppid        Payload protocol identifier.
 * @param parts       Message pieces; copied.
 * @param part_count  Number of pieces.
 * @param options     Reliability.
 * @param now_ms      Current time.
 * @return The statuses of nethernet_sctp_association_send().
 */
nethernet_status nethernet_sctp_association_send_parts(nethernet_sctp_association *association, uint16_t stream,
                                                       uint32_t ppid, const nethernet_sctp_payload_part *parts,
                                                       size_t part_count, const nethernet_sctp_send_options *options,
                                                       uint64_t now_ms);

/** @brief Asks for on_writable once the send buffer drains, after a caller refused a send by itself. */
void nethernet_sctp_association_wait_for_room(nethernet_sctp_association *association);

/** @brief Returns the payload that can still be queued before sends return NETHERNET_STATUS_WOULD_BLOCK. */
size_t nethernet_sctp_association_send_room(const nethernet_sctp_association *association);

/** @brief Returns the smoothed round trip time in milliseconds, or zero before the first measurement. */
uint64_t nethernet_sctp_association_round_trip_ms(const nethernet_sctp_association *association);

/**
 * @brief Resets an outgoing stream so its sequence numbers restart; used to close a data channel.
 *
 * @param association Established association.
 * @param stream      Stream identifier.
 * @param now_ms      Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE when the peer does not support stream resets or the
 *         association is not established, NETHERNET_STATUS_LIMIT_REACHED or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_sctp_association_reset_stream(nethernet_sctp_association *association, uint16_t stream,
                                                         uint64_t now_ms);

/**
 * @brief Starts a graceful shutdown once queued data is acknowledged; NETHERNET_SCTP_STATE_CLOSED follows.
 *
 * @param association Association.
 * @param now_ms      Current time.
 */
void nethernet_sctp_association_shutdown(nethernet_sctp_association *association, uint64_t now_ms);

/**
 * @brief Sends ABORT and closes immediately; no callback follows.
 *
 * @param association Association.
 */
void nethernet_sctp_association_abort(nethernet_sctp_association *association);

/** @brief Returns the current state. */
nethernet_sctp_state nethernet_sctp_association_state(const nethernet_sctp_association *association);

/** @brief Returns the payload queued and not yet acknowledged. */
size_t nethernet_sctp_association_buffered_bytes(const nethernet_sctp_association *association);

/** @brief Counters of the incoming data of an association. */
typedef struct nethernet_sctp_receive_counters {
    uint64_t packets;          /**< Packets handed to the association. */
    uint64_t data_chunks;      /**< DATA chunks taken. */
    uint64_t data_bytes;       /**< Their user data. */
    uint64_t duplicate_chunks; /**< DATA chunks already received. */
    uint64_t refused_chunks;   /**< DATA chunks outside the window or beyond the receive buffer. */
    size_t reassembly_bytes;   /**< Memory of the data waiting for the rest of its message. */
} nethernet_sctp_receive_counters;

/**
 * @brief Reads the counters of the incoming data.
 *
 * @param association Association.
 * @param out         Receives the counters.
 */
void nethernet_sctp_association_read_receive_counters(const nethernet_sctp_association *association,
                                                      nethernet_sctp_receive_counters *out);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_ASSOCIATION_H */
