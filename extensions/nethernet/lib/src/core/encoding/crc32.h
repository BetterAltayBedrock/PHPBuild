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
 * @file crc32.h
 * @brief CRC-32 with the IEEE 802.3 polynomial, as used by the STUN FINGERPRINT attribute.
 */

#ifndef NETHERNET_CORE_ENCODING_CRC32_H
#define NETHERNET_CORE_ENCODING_CRC32_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Computes the checksum of a byte range.
 *
 * @param data Bytes; may be null when @p size is zero.
 * @param size Number of bytes.
 * @return Checksum with the standard initial value and final inversion.
 */
uint32_t nethernet_crc32_compute(const void *data, size_t size);

#endif /* NETHERNET_CORE_ENCODING_CRC32_H */
