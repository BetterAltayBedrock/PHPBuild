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
 * @file network_stack_os.h
 * @brief Functions each platform variant of the network stack provides.
 */

#ifndef NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_OS_H
#define NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_OS_H

#include "nethernet/status.h"

/** @brief Initializes the platform socket layer; reference counted by the platform. */
nethernet_status nethernet_network_stack_os_acquire(void);

/** @brief Releases one platform reference. */
void nethernet_network_stack_os_release(void);

#endif /* NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_OS_H */
