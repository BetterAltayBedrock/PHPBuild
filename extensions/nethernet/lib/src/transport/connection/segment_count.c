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
 * @file segment_count.c
 * @brief Number of data channel segments of a NetherNet message.
 */

#include "transport/connection/segment_count.h"

uint32_t nethernet_segment_count(const size_t message_size, const size_t payload_size)
{
    if (payload_size == 0) {
        return 0;
    }

    if (message_size == 0) {
        return 1;
    }

    const size_t count = (message_size / payload_size) + (message_size % payload_size != 0 ? 1u : 0u);

    return count <= NETHERNET_SEGMENT_COUNT_LIMIT ? (uint32_t)count : 0;
}
