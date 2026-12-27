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
 * @file relay.h
 * @brief TURN relay servers for hosts and dialers that cannot be reached directly.
 */

#ifndef NETHERNET_RELAY_H
#define NETHERNET_RELAY_H

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Most TURN servers accepted by a listener or a dial. */
#define NETHERNET_TURN_SERVER_LIMIT 4u

/**
 * @brief TURN server reached over UDP, TCP or TLS with long-term credentials; the relayed transport is always UDP.
 * Each session port keeps one allocation on the
 * first server that grants it and moves to the next one when it is lost.
 */
typedef struct nethernet_turn_server {
    const char *url;      /**< "turn:host[:port][?transport=udp|tcp]" or "turns:host[:port]" for TLS over TCP. */
    const char *username; /**< User name, at most 255 bytes. */
    const char *password; /**< Password, at most 255 bytes. */
    const char *trust_anchors_pem; /**< Authorities trusted for a "turns:" server; null uses the system store. */
} nethernet_turn_server;

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_RELAY_H */
