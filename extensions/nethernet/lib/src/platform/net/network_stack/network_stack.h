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
 * @file network_stack.h
 * @brief Process-wide initialization of the operating system socket layer.
 */

#ifndef NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_H
#define NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_H

#include "nethernet/status.h"

/**
 * @brief Takes a reference on the socket layer, initializing it on first use.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 * @note Thread-safe. Every successful call is paired with nethernet_network_stack_release().
 */
nethernet_status nethernet_network_stack_acquire(void);

/**
 * @brief Drops a reference taken by nethernet_network_stack_acquire().
 *
 * @note Thread-safe.
 */
void nethernet_network_stack_release(void);

#endif /* NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_H */
