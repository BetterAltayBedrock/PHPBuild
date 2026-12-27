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
 * @file connection.h
 * @brief One NetherNet peer connection without I/O: ICE, DTLS, SCTP and the two data channels.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_CONNECTION_CONNECTION_H
#define NETHERNET_TRANSPORT_CONNECTION_CONNECTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/channel.h"
#include "nethernet/close_reason.h"
#include "nethernet/status.h"
#include "security/crypto/hmac_key.h"
#include "security/dtls/dtls_profile.h"
#include "transport/ice/ice_candidate.h"
#include "transport/ice/ice_credentials.h"
#include "transport/ice/ice_path.h"
#include "transport/sctp/sctp_association.h"
#include "transport/sctp/sctp_outbound_queue.h"

/** @brief Opaque connection. */
typedef struct nethernet_connection nethernet_connection;

/** @brief Label of the reliable channel. */
#define NETHERNET_RELIABLE_LABEL "ReliableDataChannel"

/** @brief Label of the unreliable channel. */
#define NETHERNET_UNRELIABLE_LABEL "UnreliableDataChannel"

/** @brief Connection phase. */
typedef enum nethernet_phase {
    NETHERNET_CONNECTION_CONNECTING = 0, /**< Negotiating; messages cannot be sent yet. */
    NETHERNET_CONNECTION_OPEN,           /**< Both channels are open. */
    NETHERNET_CONNECTION_CLOSING,        /**< Graceful close in progress. */
    NETHERNET_CONNECTION_CLOSED,         /**< Finished; on_closed was reported. */
} nethernet_phase;

/** @brief Connection settings. */
typedef struct nethernet_connection_config {
    bool offerer;                               /**< Sends the offer, controls ICE and creates the channels. */
    const nethernet_dtls_profile *dtls_profile; /**< Local DTLS credentials; must outlive the connection. */
    const uint8_t *local_fingerprint;           /**< SHA-256 fingerprint of the local certificate. */
    const nethernet_hmac_key *cookie_key;       /**< SCTP cookie secret; must outlive the connection. */
    uint32_t local_priority;                    /**< ICE priority of the local host candidate. */
    size_t send_buffer_limit;                   /**< Payload queued before sends return NETHERNET_STATUS_WOULD_BLOCK. */
    size_t receive_buffer_limit;                /**< SCTP receive window. */
    size_t message_limit;                       /**< Largest message joined from reliable segments. */
    uint32_t max_message_size;                  /**< SCTP message size announced in the description. */
    uint64_t handshake_timeout_ms;              /**< Time from the remote description to both channels open. */
    uint64_t close_timeout_ms;                  /**< Time a graceful close may take before it is forced. */
} nethernet_connection_config;

/** @brief Callbacks; they must not destroy the connection. */
typedef struct nethernet_connection_callbacks {
    /** @brief Transmits one UDP datagram directly or through the relay. */
    void (*send_datagram)(void *context, nethernet_ice_path path, const nethernet_address *destination,
                          const uint8_t *data, size_t size);

    /** @brief Both channels are open. */
    void (*on_open)(void *context);

    /** @brief A complete message arrived; the bytes are valid during the call only. */
    void (*on_message)(void *context, nethernet_channel channel, const uint8_t *data, size_t size);

    /** @brief Room was made after a send returned NETHERNET_STATUS_WOULD_BLOCK. */
    void (*on_writable)(void *context);

    /** @brief The connection ended; reported once. */
    void (*on_closed)(void *context, nethernet_close_reason reason);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_connection_callbacks;

/** @brief Counters of a connection. */
typedef struct nethernet_connection_metrics {
    uint64_t round_trip_ms;               /**< Smoothed SCTP round trip time; zero before the first sample. */
    uint64_t send_queue_bytes;            /**< Payload queued and not yet acknowledged. */
    uint64_t messages_received;           /**< Complete messages delivered. */
    uint64_t messages_sent;               /**< Messages accepted for sending. */
    uint64_t bytes_received;              /**< Payload delivered. */
    uint64_t bytes_sent;                  /**< Payload accepted for sending. */
    uint64_t segments_received;           /**< Reliable segments, complete messages or parts of one. */
    size_t segment_bytes;                 /**< Payload of the segments of a message still incomplete. */
    nethernet_sctp_receive_counters sctp; /**< Incoming SCTP data; zero before the association exists. */
} nethernet_connection_metrics;

/**
 * @brief Creates a connection in NETHERNET_CONNECTION_CONNECTING with fresh ICE credentials.
 *
 * @param allocator      Provider of the connection and its layers; must outlive it.
 * @param config         Settings; copied.
 * @param callbacks      Callbacks; copied.
 * @param out_connection Receives the connection, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_connection_create(const nethernet_allocator *allocator,
                                             const nethernet_connection_config *config,
                                             const nethernet_connection_callbacks *callbacks,
                                             nethernet_connection **out_connection);

/** @brief Frees the connection without notifying the peer; null is ignored. */
void nethernet_connection_destroy(nethernet_connection *connection);

/** @brief What a local description carries besides the transport parameters. */
typedef struct nethernet_description {
    const nethernet_ice_candidate *candidates; /**< Local candidates written inline, or null. */
    size_t candidate_count;                    /**< Number of candidates. */
    const char *identity;                      /**< Value of a=identity, or null. */
    bool trickle;                              /**< Announce that candidates may follow separately. */
} nethernet_description;

/**
 * @brief Writes the local description: the offer, or the answer once the offer was applied.
 *
 * @param connection  Connection.
 * @param description Contents of the description.
 * @param buffer      Destination; may be null to measure.
 * @param capacity    Destination size.
 * @param out_size    Receives the length without terminator, also when the destination is too small.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE for an answerer without the offer,
 *         NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_connection_describe(const nethernet_connection *connection,
                                               const nethernet_description *description, char *buffer,
                                               size_t capacity, size_t *out_size);

/**
 * @brief Applies the remote offer or answer and starts connectivity checks.
 *
 * @param connection Connection.
 * @param text       Description text.
 * @param size       Text size.
 * @param now_ms     Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE when already applied, NETHERNET_STATUS_MALFORMED,
 *         NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_connection_apply_remote(nethernet_connection *connection, const char *text,
                                                   size_t size, uint64_t now_ms);

/**
 * @brief Adds a remote candidate received separately from the description.
 *
 * @param connection Connection.
 * @param text       Candidate line.
 * @param size       Line size.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED for unusable candidates, NETHERNET_STATUS_INVALID_STATE
 * before
 *         the remote description, or NETHERNET_STATUS_LIMIT_REACHED.
 */
nethernet_status nethernet_connection_add_candidate(nethernet_connection *connection, const char *text,
                                                    size_t size);

/**
 * @brief Processes one UDP datagram from the connection's socket.
 *
 * @param connection Connection.
 * @param path       Path the datagram arrived on.
 * @param source     Sender address.
 * @param data       Datagram.
 * @param size       Datagram size.
 * @param now_ms     Current time.
 */
void nethernet_connection_receive(nethernet_connection *connection, nethernet_ice_path path,
                                  const nethernet_address *source, const uint8_t *data, size_t size, uint64_t now_ms);

/**
 * @brief Runs the timers of every layer that are due.
 *
 * @param connection Connection.
 * @param now_ms     Current time.
 * @return Time of the next call, or UINT64_MAX when nothing is scheduled.
 */
uint64_t nethernet_connection_poll(nethernet_connection *connection, uint64_t now_ms);

/**
 * @brief Sends one message gathered from several buffers.
 *
 * Reliable messages are split into segments; unreliable ones travel in one message with a zero header.
 *
 * @param connection Open connection.
 * @param channel    Channel.
 * @param parts      Message pieces; copied.
 * @param part_count Number of pieces.
 * @param now_ms     Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_CLOSED when not open, NETHERNET_STATUS_MESSAGE_TOO_LARGE,
 *         NETHERNET_STATUS_WOULD_BLOCK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_connection_send(nethernet_connection *connection, nethernet_channel channel,
                                           const nethernet_sctp_payload_part *parts, size_t part_count,
                                           uint64_t now_ms);

/**
 * @brief Starts a graceful close; on_closed with NETHERNET_CLOSE_LOCAL follows, at once when nothing is open yet.
 *
 * @param connection Connection.
 * @param now_ms     Current time.
 */
void nethernet_connection_close(nethernet_connection *connection, uint64_t now_ms);

/**
 * @brief Ends the connection at once with @p reason, notifying the peer when possible.
 *
 * @param connection Connection.
 * @param reason     Reason reported through on_closed.
 */
void nethernet_connection_fail(nethernet_connection *connection, nethernet_close_reason reason);

/** @brief Copies the local ICE credentials. */
void nethernet_connection_local_credentials(const nethernet_connection *connection,
                                            nethernet_ice_credentials *out);

/** @brief Returns the current phase. */
nethernet_phase nethernet_connection_phase(const nethernet_connection *connection);

/**
 * @brief Enables a path for connectivity checks; see nethernet_ice_agent_add_path().
 *
 * @param connection     Connection.
 * @param path           Path.
 * @param local_priority Priority of the local candidate of the path.
 * @return The statuses of nethernet_ice_agent_add_path().
 */
nethernet_status nethernet_connection_add_path(nethernet_connection *connection, nethernet_ice_path path,
                                               uint32_t local_priority);

/**
 * @brief Disables a path; see nethernet_ice_agent_remove_path().
 *
 * @param connection Connection.
 * @param path       Path.
 */
void nethernet_connection_remove_path(nethernet_connection *connection, nethernet_ice_path path);

/** @brief Returns the address of the selected ICE pair, or null before one is selected. */
const nethernet_address *nethernet_connection_remote_address(const nethernet_connection *connection);

/**
 * @brief Returns the largest message accepted by nethernet_connection_send() on a channel.
 *
 * @param connection Connection whose remote description was applied.
 * @param channel    Channel.
 * @return Size in bytes.
 */
size_t nethernet_connection_message_limit(const nethernet_connection *connection, nethernet_channel channel);

/** @brief Fills the counters. */
void nethernet_connection_read_metrics(const nethernet_connection *connection,
                                       nethernet_connection_metrics *out);

#endif /* NETHERNET_TRANSPORT_CONNECTION_CONNECTION_H */
