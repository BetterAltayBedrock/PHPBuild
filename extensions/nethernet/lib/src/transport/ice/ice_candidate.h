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
 * @file ice_candidate.h
 * @brief ICE candidate and the priority formulas of RFC 8445.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_ICE_CANDIDATE_H
#define NETHERNET_TRANSPORT_ICE_ICE_CANDIDATE_H

#include <stdint.h>

#include "nethernet/address.h"

/** @brief Origin of a candidate address. */
typedef enum nethernet_ice_candidate_type {
    NETHERNET_ICE_CANDIDATE_HOST = 0,         /**< Address of a local interface. */
    NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE, /**< Public address seen by a STUN server or configured. */
    NETHERNET_ICE_CANDIDATE_PEER_REFLEXIVE,   /**< Address learned from an incoming check. */
    NETHERNET_ICE_CANDIDATE_RELAYED,          /**< Address allocated on a TURN server. */
} nethernet_ice_candidate_type;

/** @brief Transport address offered for connectivity checks; component 1 over UDP. */
typedef struct nethernet_ice_candidate {
    nethernet_ice_candidate_type type; /**< Origin. */
    nethernet_address address;         /**< Transport address. */
    uint32_t priority;                 /**< Priority as announced by its owner. */
} nethernet_ice_candidate;

/**
 * @brief Computes the priority of a component-1 candidate.
 *
 * @param type             Candidate type.
 * @param local_preference Preference among candidates of the same type, 0 to 65535.
 * @return Priority from RFC 8445, section 5.1.2.1.
 */
uint32_t nethernet_ice_candidate_priority(nethernet_ice_candidate_type type, uint16_t local_preference);

/**
 * @brief Computes the priority of a candidate pair.
 *
 * @param controlling_priority Priority of the candidate of the controlling agent.
 * @param controlled_priority  Priority of the candidate of the controlled agent.
 * @return Pair priority from RFC 8445, section 6.1.2.3.
 */
uint64_t nethernet_ice_candidate_pair_priority(uint32_t controlling_priority, uint32_t controlled_priority);

#endif /* NETHERNET_TRANSPORT_ICE_ICE_CANDIDATE_H */
