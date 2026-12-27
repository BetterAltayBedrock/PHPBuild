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
 * @file network_stack_unix.c
 * @brief Linux variant of the network stack; sockets need no process-wide setup.
 */

#include "platform/net/network_stack/network_stack_os.h"

nethernet_status nethernet_network_stack_os_acquire(void)
{
    return NETHERNET_STATUS_OK;
}

void nethernet_network_stack_os_release(void)
{
    /* POSIX sockets need no stack to release, unlike Winsock. */
}
