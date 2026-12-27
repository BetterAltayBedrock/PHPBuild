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
 * @file channel.h
 * @brief The two NetherNet data channels of a session.
 */

#ifndef NETHERNET_CHANNEL_H
#define NETHERNET_CHANNEL_H

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Data channel of a NetherNet session. */
typedef enum nethernet_channel {
    NETHERNET_CHANNEL_RELIABLE = 0,   /**< "ReliableDataChannel": ordered, retransmitted, split into segments. */
    NETHERNET_CHANNEL_UNRELIABLE = 1, /**< "UnreliableDataChannel": unordered, never retransmitted, never split. */
} nethernet_channel;

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_CHANNEL_H */
