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
 * @file crc32.h
 * @brief CRC-32 with the IEEE 802.3 polynomial, as used by the STUN FINGERPRINT attribute.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
