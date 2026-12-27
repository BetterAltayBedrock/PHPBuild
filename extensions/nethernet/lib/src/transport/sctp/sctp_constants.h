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
 * @file sctp_constants.h
 * @brief SCTP chunk types, parameter types and limits used by the data channel transport (RFC 9260).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_CONSTANTS_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_CONSTANTS_H

#define NETHERNET_SCTP_COMMON_HEADER_SIZE 12u   /**< Ports, verification tag and checksum. */
#define NETHERNET_SCTP_CHUNK_HEADER_SIZE  4u    /**< Type, flags and length. */
#define NETHERNET_SCTP_DATA_HEADER_SIZE   16u   /**< DATA chunk header including the chunk header. */
#define NETHERNET_SCTP_PACKET_LIMIT       1100u /**< Largest packet sent; it fits one DTLS record within any path
                                                     MTU. */

/**
 * @brief Largest packet accepted: one DTLS record of plaintext. Peers size their packets by their own path MTU,
 *        which for the game client is above NETHERNET_SCTP_PACKET_LIMIT.
 */
#define NETHERNET_SCTP_RECEIVE_PACKET_LIMIT 16384u
#define NETHERNET_SCTP_PORT                 5000u /**< Port used by WebRTC data channels on both sides. */

/** @brief Largest user data carried by one DATA chunk in a packet of NETHERNET_SCTP_PACKET_LIMIT. */
#define NETHERNET_SCTP_FRAGMENT_LIMIT                                                                                  \
    (NETHERNET_SCTP_PACKET_LIMIT - NETHERNET_SCTP_COMMON_HEADER_SIZE - NETHERNET_SCTP_DATA_HEADER_SIZE)

#define NETHERNET_SCTP_CHUNK_DATA              0u
#define NETHERNET_SCTP_CHUNK_INIT              1u
#define NETHERNET_SCTP_CHUNK_INIT_ACK          2u
#define NETHERNET_SCTP_CHUNK_SACK              3u
#define NETHERNET_SCTP_CHUNK_HEARTBEAT         4u
#define NETHERNET_SCTP_CHUNK_HEARTBEAT_ACK     5u
#define NETHERNET_SCTP_CHUNK_ABORT             6u
#define NETHERNET_SCTP_CHUNK_SHUTDOWN          7u
#define NETHERNET_SCTP_CHUNK_SHUTDOWN_ACK      8u
#define NETHERNET_SCTP_CHUNK_ERROR             9u
#define NETHERNET_SCTP_CHUNK_COOKIE_ECHO       10u
#define NETHERNET_SCTP_CHUNK_COOKIE_ACK        11u
#define NETHERNET_SCTP_CHUNK_SHUTDOWN_COMPLETE 14u
#define NETHERNET_SCTP_CHUNK_RECONFIG          130u
#define NETHERNET_SCTP_CHUNK_FORWARD_TSN       192u

/** @brief What the type of an unknown chunk asks the receiver to do (RFC 9260 section 3.2). */
#define NETHERNET_SCTP_CHUNK_UNKNOWN_SKIP   0x80u /**< Skip it and go on with the packet. */
#define NETHERNET_SCTP_CHUNK_UNKNOWN_REPORT 0x40u /**< Report it to the sender. */

/** @brief The same for an unknown parameter (RFC 9260 section 3.2.1). */
#define NETHERNET_SCTP_PARAMETER_UNKNOWN_SKIP   0x8000u /**< Skip it and go on with the chunk. */
#define NETHERNET_SCTP_PARAMETER_UNKNOWN_REPORT 0x4000u /**< Report it to the sender. */

#define NETHERNET_SCTP_DATA_FLAG_END       0x01u /**< Last fragment of a message. */
#define NETHERNET_SCTP_DATA_FLAG_BEGIN     0x02u /**< First fragment of a message. */
#define NETHERNET_SCTP_DATA_FLAG_UNORDERED 0x04u /**< Delivered without ordering. */
#define NETHERNET_SCTP_ABORT_FLAG_T        0x01u /**< Verification tag reflected. */

#define NETHERNET_SCTP_PARAMETER_HEARTBEAT_INFO        1u
#define NETHERNET_SCTP_PARAMETER_STATE_COOKIE          7u
#define NETHERNET_SCTP_PARAMETER_SUPPORTED_EXTENSIONS  0x8008u
#define NETHERNET_SCTP_PARAMETER_FORWARD_TSN_SUPPORTED 0xc000u
#define NETHERNET_SCTP_PARAMETER_OUTGOING_RESET        13u
#define NETHERNET_SCTP_PARAMETER_RECONFIG_RESPONSE     16u

#define NETHERNET_SCTP_CAUSE_INVALID_STREAM     1u
#define NETHERNET_SCTP_CAUSE_UNRECOGNIZED_CHUNK 6u
#define NETHERNET_SCTP_CAUSE_NO_USER_DATA       9u

#define NETHERNET_SCTP_STREAM_COUNT                65535u /**< Streams announced in each direction. */
#define NETHERNET_SCTP_RTO_INITIAL_MS              500u   /**< Retransmission timeout before the first measurement. */
#define NETHERNET_SCTP_RTO_MIN_MS                  200u   /**< Lower bound of the retransmission timeout. */
#define NETHERNET_SCTP_RTO_MAX_MS                  6000u  /**< Upper bound of the retransmission timeout. */
#define NETHERNET_SCTP_INIT_RETRANSMISSIONS        8u     /**< INIT or COOKIE ECHO attempts before failing. */
#define NETHERNET_SCTP_ASSOCIATION_RETRANSMISSIONS 10u    /**< Consecutive timeouts before failing. */
#define NETHERNET_SCTP_DELAYED_SACK_MS             100u   /**< Longest delay of a SACK. */
#define NETHERNET_SCTP_HEARTBEAT_INTERVAL_MS       30000u /**< Idle time between heartbeats. */
#define NETHERNET_SCTP_COOKIE_LIFETIME_MS          60000u /**< Validity of a state cookie. */
#define NETHERNET_SCTP_REPLIES_PER_PACKET          2u     /**< Errors and acknowledgements one packet can ask for. */

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_CONSTANTS_H */
