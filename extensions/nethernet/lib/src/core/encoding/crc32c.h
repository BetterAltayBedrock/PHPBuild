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
 * @file crc32c.h
 * @brief CRC-32C with the Castagnoli polynomial, as used by the SCTP common header.
 */

#ifndef NETHERNET_CORE_ENCODING_CRC32C_H
#define NETHERNET_CORE_ENCODING_CRC32C_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Computes the checksum of a byte range.
 *
 * @param data Bytes; may be null when @p size is zero.
 * @param size Number of bytes.
 * @return Checksum with the standard initial value and final inversion.
 */
uint32_t nethernet_crc32c_compute(const void *data, size_t size);

/** @brief State of a checksum computed in parts, before any byte. */
#define NETHERNET_CRC32C_INITIAL 0xffffffffu

/**
 * @brief Adds bytes to a checksum computed in parts.
 *
 * @param state NETHERNET_CRC32C_INITIAL, or the result of the previous part.
 * @param data  Bytes; may be null when @p size is zero.
 * @param size  Number of bytes.
 * @return State after these bytes; nethernet_crc32c_finish() turns it into the checksum.
 */
uint32_t nethernet_crc32c_update(uint32_t state, const void *data, size_t size);

/**
 * @brief Turns the state of a checksum computed in parts into the checksum.
 *
 * @param state State after the last part.
 * @return Checksum, equal to nethernet_crc32c_compute() over all the parts in order.
 */
uint32_t nethernet_crc32c_finish(uint32_t state);

#endif /* NETHERNET_CORE_ENCODING_CRC32C_H */
