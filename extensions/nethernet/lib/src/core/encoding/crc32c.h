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
 * @file crc32c.h
 * @brief CRC-32C with the Castagnoli polynomial, as used by the SCTP common header.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
