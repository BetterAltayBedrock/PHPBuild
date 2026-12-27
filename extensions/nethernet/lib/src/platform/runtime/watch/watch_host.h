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
 * @file watch_host.h
 * @brief Platform state shared by the watches of a runtime.
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_HOST_H
#define NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_HOST_H

#include "nethernet/allocator.h"

/** @brief State a platform keeps for all the watches of one runtime; none on Linux. */
typedef struct nethernet_watch_host nethernet_watch_host;

/**
 * @brief Frees the state; null is ignored.
 *
 * @param host      State created by the first watch of the runtime.
 * @param allocator Provider it came from.
 * @note Called once the loops of the runtime are destroyed.
 */
void nethernet_watch_host_destroy(nethernet_watch_host *host, const nethernet_allocator *allocator);

#endif /* NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_HOST_H */
