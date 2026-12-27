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
 * @file sdp_description.h
 * @brief Session descriptions of NetherNet offers and answers: one data channel section over DTLS and SCTP.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SDP_SDP_DESCRIPTION_H
#define NETHERNET_TRANSPORT_SDP_SDP_DESCRIPTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "core/encoding/text_view.h"
#include "security/crypto/digest.h"
#include "transport/ice/ice_candidate.h"
#include "transport/ice/ice_credentials.h"

#define NETHERNET_SDP_CANDIDATE_LIMIT      16u    /**< Candidate lines kept when parsing. */
#define NETHERNET_SDP_DEFAULT_SCTP_PORT    5000u  /**< SCTP port when a=sctp-port is absent. */
#define NETHERNET_SDP_DEFAULT_MESSAGE_SIZE 65536u /**< Message size when a=max-message-size is absent (RFC 8841). */

/** @brief Media identification of the only section, the data channels. */
#define NETHERNET_SDP_MID_DATA "0"

/** @brief DTLS role attribute (RFC 4145 and RFC 8842). */
typedef enum nethernet_sdp_setup {
    NETHERNET_SDP_SETUP_NONE = 0, /**< Absent. */
    NETHERNET_SDP_SETUP_ACTPASS,  /**< Offerer lets the answerer choose. */
    NETHERNET_SDP_SETUP_ACTIVE,   /**< DTLS client. */
    NETHERNET_SDP_SETUP_PASSIVE,  /**< DTLS server. */
} nethernet_sdp_setup;

/** @brief Decoded description; every view points into the parsed text. */
typedef struct nethernet_sdp_description {
    uint64_t session_id;                        /**< Session identifier of the o= line. */
    bool data_channel;                          /**< Has an "m=application ... webrtc-datachannel" section. */
    bool ice_lite;                              /**< The peer is an ICE lite agent. */
    nethernet_text_view ice_ufrag;              /**< ICE username fragment. */
    nethernet_text_view ice_password;           /**< ICE password. */
    bool has_fingerprint;                       /**< A SHA-256 fingerprint was found. */
    uint8_t fingerprint[NETHERNET_SHA256_SIZE]; /**< Certificate fingerprint. */
    nethernet_sdp_setup setup;                  /**< DTLS role. */
    nethernet_text_view mid;                    /**< Media identification. */
    uint16_t sctp_port;                         /**< SCTP port. */
    uint32_t max_message_size;                  /**< Largest message the peer accepts; zero means unlimited. */
    nethernet_text_view identity;               /**< Value of a=identity, if present. */
    size_t candidate_count;                     /**< Entries used in @c candidates. */
    nethernet_text_view candidates[NETHERNET_SDP_CANDIDATE_LIMIT]; /**< Values of the a=candidate lines. */
} nethernet_sdp_description;

/** @brief Values written into a local description. */
typedef struct nethernet_sdp_local_description {
    uint64_t session_id;                          /**< Session identifier. */
    const nethernet_ice_credentials *credentials; /**< ICE credentials. */
    const uint8_t *fingerprint;                   /**< SHA-256 fingerprint of the local certificate. */
    nethernet_sdp_setup setup;                    /**< DTLS role. */
    const char *mid;                              /**< Media identification, usually NETHERNET_SDP_MID_DATA. */
    uint32_t max_message_size;                    /**< Largest message accepted. */
    const char *identity;                         /**< Value of a=identity, or null. */
    bool trickle;                                 /**< Announce that candidates may follow separately. */
    const nethernet_ice_candidate *candidates;    /**< Candidates written inline, or null. */
    size_t candidate_count;                       /**< Number of candidates. */
} nethernet_sdp_local_description;

/**
 * @brief Decodes a description.
 *
 * Unknown lines are ignored. Candidates past NETHERNET_SDP_CANDIDATE_LIMIT are dropped.
 *
 * @param text Description text; lines end with CRLF or LF.
 * @param size Text size.
 * @param out  Receives the fields.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when the version line, the data channel section, the ICE
 *         credentials or the SHA-256 fingerprint is missing or invalid.
 */
nethernet_status nethernet_sdp_description_parse(const char *text, size_t size, nethernet_sdp_description *out);

/**
 * @brief Encodes a local description with CRLF line ends.
 *
 * The fingerprint and the identity are session-level attributes placed before the media section, as NetherNet
 * hosts expect.
 *
 * @param local    Values to write.
 * @param buffer   Destination; may be null to measure.
 * @param capacity Destination size; a terminator is written when it fits.
 * @param out_size Receives the length without terminator, also when the destination is too small.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_sdp_description_write(const nethernet_sdp_local_description *local, char *buffer,
                                                 size_t capacity, size_t *out_size);

#endif /* NETHERNET_TRANSPORT_SDP_SDP_DESCRIPTION_H */
