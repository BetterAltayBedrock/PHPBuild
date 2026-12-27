/*
 * Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file test_reset_connection.c
 * @brief Test helper that makes a TCP connection and resets it at once.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
