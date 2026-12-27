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
 * @file connection_record.h
 * @brief Internal layout of a NetherNet connection and the functions shared by its source files.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_CONNECTION_CONNECTION_RECORD_H
#define NETHERNET_TRANSPORT_CONNECTION_CONNECTION_RECORD_H

#include "core/timing/timer.h"
#include "security/dtls/dtls_transport.h"
#include "transport/channel/data_channel_registry.h"
#include "transport/connection/connection.h"
#include "transport/connection/segment_reassembler.h"
#include "transport/ice/ice_agent.h"
#include "transport/ice/ice_credentials.h"
#include "transport/sctp/sctp_association.h"

/** @brief Largest datagram kept while the ICE pair is not selected yet. */
#define NETHERNET_EARLY_DATAGRAM_LIMIT 2048u

/** @brief Connection. */
struct nethernet_connection {
    const nethernet_allocator *allocator;      /**< Provider of everything below. */
    nethernet_connection_config config;        /**< Settings. */
    nethernet_connection_callbacks callbacks;  /**< Callbacks. */
    nethernet_phase phase;                     /**< Current phase. */
    uint64_t now_ms;                           /**< Time of the current call. */
    uint64_t session_id;                       /**< SDP session identifier. */
    nethernet_ice_credentials credentials;     /**< Local ICE credentials. */
    nethernet_ice_agent *ice;                  /**< Connectivity checks. */
    nethernet_dtls_transport *dtls;            /**< Created with the remote description. */
    nethernet_sctp_association *sctp;          /**< Created with the remote description. */
    nethernet_data_channel_registry channels;  /**< Valid when @c sctp exists. */
    nethernet_data_channel *reliable;          /**< "ReliableDataChannel" once open. */
    nethernet_data_channel *unreliable;        /**< "UnreliableDataChannel" once open. */
    nethernet_segment_reassembler reassembler; /**< Joins reliable segments. */
    bool remote_applied;                       /**< The remote description was applied. */
    bool dtls_client;                          /**< This side starts the DTLS handshake. */
    bool dtls_started;                         /**< The DTLS handshake was started. */
    uint32_t remote_message_limit;             /**< Largest message the peer accepts. */
    bool has_selected;                         /**< An ICE pair is selected. */
    nethernet_address selected;                /**< Address of the selected pair. */
    nethernet_ice_path selected_path;          /**< Path of the selected pair. */
    uint8_t *early_datagram;                   /**< DTLS datagram that arrived before the selection. */
    size_t early_size;                         /**< Its size. */
    nethernet_address early_source;            /**< Its sender. */
    nethernet_ice_path early_path;             /**< The path it arrived on. */
    uint64_t handshake_deadline;               /**< End of the setup time. */
    uint64_t close_deadline;                   /**< End of the graceful close time. */
    bool reported;                             /**< on_closed was called. */
    nethernet_connection_metrics metrics;      /**< Counters. */
};

/** @brief Moves to NETHERNET_CONNECTION_CLOSED and reports @p reason once. */
void nethernet_connection_finish(nethernet_connection *connection, nethernet_close_reason reason);

/** @brief Creates the DTLS transport, the SCTP association and the channel registry. */
nethernet_status nethernet_connection_create_transport(nethernet_connection *connection,
                                                       const uint8_t remote_fingerprint[NETHERNET_SHA256_SIZE]);

/** @brief Returns the ICE callbacks bound to @p connection. */
nethernet_ice_agent_callbacks nethernet_connection_ice_callbacks(nethernet_connection *connection);

#endif /* NETHERNET_TRANSPORT_CONNECTION_CONNECTION_RECORD_H */
