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
 * @file sctp_serial.h
 * @brief Serial number arithmetic for TSNs (32 bits) and stream sequence numbers (16 bits), RFC 1982.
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
