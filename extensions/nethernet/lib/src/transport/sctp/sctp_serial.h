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
 * @file sctp_serial.h
 * @brief Serial number arithmetic for TSNs (32 bits) and stream sequence numbers (16 bits), RFC 1982.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_SERIAL_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_SERIAL_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Returns true when TSN @p left precedes @p right. */
static inline bool nethernet_sctp_tsn_before(const uint32_t left, const uint32_t right)
{
    return (int32_t)(left - right) < 0;
}

/** @brief Returns true when TSN @p left precedes or equals @p right. */
static inline bool nethernet_sctp_tsn_not_after(const uint32_t left, const uint32_t right)
{
    return (int32_t)(left - right) <= 0;
}

/** @brief Returns true when stream sequence number @p left precedes @p right. */
static inline bool nethernet_sctp_ssn_before(const uint16_t left, const uint16_t right)
{
    return (int16_t)(uint16_t)(left - right) < 0;
}

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_SERIAL_H */
