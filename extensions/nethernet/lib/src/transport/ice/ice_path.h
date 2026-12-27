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
 * @file ice_path.h
 * @brief Ways a datagram travels between the local socket and a remote candidate: directly or through a TURN relay.
 */

#ifndef NETHERNET_TRANSPORT_ICE_ICE_PATH_H
#define NETHERNET_TRANSPORT_ICE_ICE_PATH_H

/** @brief Local base of a candidate pair. */
typedef enum nethernet_ice_path {
    NETHERNET_ICE_PATH_DIRECT = 0, /**< From the session socket; host and server-reflexive candidates. */
    NETHERNET_ICE_PATH_RELAY,      /**< Through the TURN allocation of the socket; relayed candidate. */
    NETHERNET_ICE_PATH_COUNT,      /**< Number of paths; not a path. */
} nethernet_ice_path;

#endif /* NETHERNET_TRANSPORT_ICE_ICE_PATH_H */
