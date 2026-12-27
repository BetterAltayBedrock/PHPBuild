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
 * @file endpoint_names.h
 * @brief Names of endpoint signaling, equal on the listener and on the dialing side.
 */

#ifndef NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_NAMES_H
#define NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_NAMES_H

/** @brief Port a listener serves the endpoint on unless told otherwise. */
#define NETHERNET_ENDPOINT_DEFAULT_PORT 7551u

/** @brief Path of the announcement; a join adds "/" and the network ID of the player. */
#define NETHERNET_ENDPOINT_PATH_JOIN "/v1/join"

/** @brief Media type of offers and answers. */
#define NETHERNET_ENDPOINT_MEDIA_SDP "application/sdp"

#endif /* NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_NAMES_H */
