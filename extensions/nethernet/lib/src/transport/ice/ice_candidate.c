/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file ice_candidate.c
 * @brief ICE candidate and the priority formulas of RFC 8445.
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
