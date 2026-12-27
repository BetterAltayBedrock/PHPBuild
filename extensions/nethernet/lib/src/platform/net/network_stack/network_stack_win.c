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
 * @file network_stack_win.c
 * @brief Windows variant of the network stack: Winsock start-up and clean-up.
 */

#include <winsock2.h>

#include "platform/net/network_stack/network_stack_os.h"
#include "platform/net/winsock_constants_win.h"

nethernet_status nethernet_network_stack_os_acquire(void)
{
    /* WSAStartup and WSACleanup are reference counted by Winsock itself. */
    WSADATA data;

    return WSAStartup(NETHERNET_WINSOCK_VERSION_2_2, &data) == 0 ? NETHERNET_STATUS_OK
                                                                 : NETHERNET_STATUS_SYSTEM_FAILURE;
}

void nethernet_network_stack_os_release(void)
{
    WSACleanup();
}
