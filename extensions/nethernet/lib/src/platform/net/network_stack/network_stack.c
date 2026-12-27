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
 * @file network_stack.c
 * @brief Process-wide initialization of the operating system socket layer.
 */

#include "platform/net/network_stack/network_stack.h"

#include "platform/net/network_stack/network_stack_os.h"

nethernet_status nethernet_network_stack_acquire(void)
{
    return nethernet_network_stack_os_acquire();
}

void nethernet_network_stack_release(void)
{
    nethernet_network_stack_os_release();
}
