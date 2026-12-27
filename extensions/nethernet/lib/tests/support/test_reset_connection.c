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
 * @file test_reset_connection.c
 * @brief Test helper that makes a TCP connection and resets it at once.
 */

#include "test_reset_connection.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>

typedef SOCKET test_socket;
#else
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#define INVALID_SOCKET (-1)
#define closesocket    close

typedef int test_socket;
#endif

#include "platform/net/socket_address/socket_address.h"

bool test_reset_connection(const nethernet_address *remote)
{
    nethernet_socket_address native;

    if (nethernet_socket_address_from_address(remote, remote->family, &native) != NETHERNET_STATUS_OK) {
        return false;
    }

    const int domain = remote->family == NETHERNET_ADDRESS_IPV6 ? AF_INET6 : AF_INET;
    const test_socket handle = socket(domain, SOCK_STREAM, IPPROTO_TCP);

    if (handle == INVALID_SOCKET) {
        return false;
    }

    /* Closing with a linger time of zero sends a reset instead of the normal end of the connection. */
    const struct linger reset = {.l_onoff = 1, .l_linger = 0};
    const bool connected = connect(handle, (const void *)native.storage, (socklen_t)native.length) == 0 &&
                           setsockopt(handle, SOL_SOCKET, SO_LINGER, (const void *)&reset, sizeof(reset)) == 0;
    closesocket(handle);

    return connected;
}
