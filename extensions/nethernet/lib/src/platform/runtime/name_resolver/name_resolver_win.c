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
 * @file name_resolver_win.c
 * @brief Blocking name resolution with GetAddrInfoW.
 */

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif

#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include "platform/net/socket_address/socket_address.h"
#include "platform/runtime/name_resolver/name_resolver_os.h"

enum { host_limit = 256 };

nethernet_status nethernet_name_resolver_os_lookup(const char *host, const uint16_t port,
                                                   nethernet_address *out_addresses, const size_t capacity,
                                                   size_t *out_count)
{
    wchar_t wide[host_limit];
    *out_count = 0;

    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, host, -1, wide, host_limit) == 0) {
        return NETHERNET_STATUS_UNREACHABLE;
    }

    ADDRINFOW hints;
    ADDRINFOW *list = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_ADDRCONFIG;
    const int result = GetAddrInfoW(wide, NULL, &hints, &list);

    if (result == WSATRY_AGAIN) {
        return NETHERNET_STATUS_TIMED_OUT;
    }

    if (result == WSAHOST_NOT_FOUND || result == WSANO_DATA) {
        return NETHERNET_STATUS_UNREACHABLE;
    }

    if (result != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    for (const ADDRINFOW *entry = list; entry != NULL && *out_count < capacity; entry = entry->ai_next) {
        nethernet_socket_address native = {.length = (uint32_t)entry->ai_addrlen};
        nethernet_address address;

        if (entry->ai_addrlen > sizeof(native.storage)) {
            continue;
        }

        memcpy(native.storage, entry->ai_addr, entry->ai_addrlen);

        if (nethernet_socket_address_to_address(&native, &address) != NETHERNET_STATUS_OK) {
            continue;
        }

        address.port = port;
        out_addresses[(*out_count)++] = address;
    }

    FreeAddrInfoW(list);

    return *out_count > 0 ? NETHERNET_STATUS_OK : NETHERNET_STATUS_UNREACHABLE;
}
