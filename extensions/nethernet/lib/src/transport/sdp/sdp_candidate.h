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
 * @file sdp_candidate.h
 * @brief ICE candidate attributes of an SDP or a CANDIDATEADD signal (RFC 8839 section 5.1).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SDP_SDP_CANDIDATE_H
#define NETHERNET_TRANSPORT_SDP_SDP_CANDIDATE_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "transport/ice/ice_candidate.h"

/** @brief Start of an attribute line. */
#define NETHERNET_SDP_LINE_ATTRIBUTE "a="

/** @brief Attribute of a candidate, up to its value. */
#define NETHERNET_SDP_ATTRIBUTE_CANDIDATE "candidate:"

/**
 * @brief Decodes a UDP candidate for component 1.
 *
 * Accepts the value with or without the "a=" and "candidate:" prefixes; extensions after the type are ignored.
 *
 * @param text Candidate text; not necessarily terminated.
 * @param size Text size.
 * @param out  Receives the type, address and priority.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED for text that is not a usable candidate: other transports
 *         or components, host names and unknown types.
 */
nethernet_status nethernet_sdp_candidate_parse(const char *text, size_t size, nethernet_ice_candidate *out);

/**
 * @brief Encodes a candidate as "candidate:<foundation> 1 udp <priority> <address> <port> typ <type>".
 *
 * Non-host candidates carry "raddr 0.0.0.0 rport 0" so the line stays valid without revealing related addresses.
 *
 * @param candidate  Candidate.
 * @param foundation Foundation, one to 32 ice-chars.
 * @param buffer     Destination; may be null to measure.
 * @param capacity   Destination size; a terminator is written when it fits.
 * @param out_size   Receives the length without terminator, also when the destination is too small.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_sdp_candidate_format(const nethernet_ice_candidate *candidate, const char *foundation,
                                                char *buffer, size_t capacity, size_t *out_size);

/**
 * @brief Encodes a candidate sent in a signal of its own: the line of nethernet_sdp_candidate_format() followed by
 *        "generation 0 ufrag <ufrag> network-id <number> network-cost 0", as the game writes it.
 *
 * @param candidate Candidate.
 * @param number    Position of the candidate among those of the session, from one; foundation and network ID.
 * @param ufrag     Local ICE user name fragment.
 * @param buffer    Destination.
 * @param capacity  Destination size; a terminator is written when it fits.
 * @param out_size  Receives the length without terminator, also when the destination is too small.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_sdp_candidate_format_signal(const nethernet_ice_candidate *candidate, uint32_t number,
                                                       const char *ufrag, char *buffer, size_t capacity,
                                                       size_t *out_size);

#endif /* NETHERNET_TRANSPORT_SDP_SDP_CANDIDATE_H */
