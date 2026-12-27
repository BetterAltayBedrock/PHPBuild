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
 * @file crc32c.c
 * @brief CRC-32C with the Castagnoli polynomial, as used by the SCTP common header.
 */

#include "core/encoding/crc32c.h"

#include "core/encoding/crc32c_tables.h"

uint32_t nethernet_crc32c_update(uint32_t state, const void *data, size_t size)
{
    const uint8_t *bytes = data;

    /* Every packet is summed whole, so the time per byte matters. The bytes are read one by one, which works for any
     * alignment and byte order. */
    for (; size >= CRC32C_STEP; size -= CRC32C_STEP, bytes += CRC32C_STEP) {
        state = crc32c_tables[7][(state ^ bytes[0]) & 0xffu] ^ crc32c_tables[6][((state >> 8) ^ bytes[1]) & 0xffu] ^
                crc32c_tables[5][((state >> 16) ^ bytes[2]) & 0xffu] ^ crc32c_tables[4][(state >> 24) ^ bytes[3]] ^
                crc32c_tables[3][bytes[4]] ^ crc32c_tables[2][bytes[5]] ^ crc32c_tables[1][bytes[6]] ^
                crc32c_tables[0][bytes[7]];
    }

    for (; size > 0; --size, ++bytes) {
        state = crc32c_tables[0][(state ^ *bytes) & 0xffu] ^ (state >> 8);
    }

    return state;
}

uint32_t nethernet_crc32c_finish(const uint32_t state)
{
    return state ^ 0xffffffffu;
}

uint32_t nethernet_crc32c_compute(const void *data, const size_t size)
{
    return nethernet_crc32c_finish(nethernet_crc32c_update(NETHERNET_CRC32C_INITIAL, data, size));
}
