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
 * @file ice_candidate.c
 * @brief ICE candidate and the priority formulas of RFC 8445.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/ice/ice_candidate.h"

uint32_t nethernet_ice_candidate_priority(const nethernet_ice_candidate_type type, const uint16_t local_preference)
{
    static const uint32_t type_preferences[] = {
        [NETHERNET_ICE_CANDIDATE_HOST] = 126,
        [NETHERNET_ICE_CANDIDATE_SERVER_REFLEXIVE] = 100,
        [NETHERNET_ICE_CANDIDATE_PEER_REFLEXIVE] = 110,
        [NETHERNET_ICE_CANDIDATE_RELAYED] = 0,
    };

    return (type_preferences[type] << 24) | ((uint32_t)local_preference << 8) | (256u - 1u);
}

uint64_t nethernet_ice_candidate_pair_priority(const uint32_t controlling_priority, const uint32_t controlled_priority)
{
    const uint64_t low = controlling_priority < controlled_priority ? controlling_priority : controlled_priority;
    const uint64_t high = controlling_priority > controlled_priority ? controlling_priority : controlled_priority;

    return (low << 32) + (2u * high) + (controlling_priority > controlled_priority ? 1u : 0u);
}
