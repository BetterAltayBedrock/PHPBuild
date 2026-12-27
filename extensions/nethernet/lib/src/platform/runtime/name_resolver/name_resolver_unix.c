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
 * @file name_resolver_unix.c
 * @brief Blocking name resolution with getaddrinfo.
 */

#define _GNU_SOURCE

#include <netdb.h>
#include <string.h>
#include <sys/socket.h>

#include "platform/net/socket_address/socket_address.h"
#include "platform/runtime/name_resolver/name_resolver_os.h"

nethernet_status nethernet_name_resolver_os_lookup(const char *host, uint16_t port, nethernet_address *out_addresses,
                                                   size_t capacity, size_t *out_count)
{
    struct addrinfo hints;
    struct addrinfo *list = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_ADDRCONFIG;
    *out_count = 0;
    int result = getaddrinfo(host, NULL, &hints, &list);

    if (result == EAI_AGAIN) {
        return NETHERNET_STATUS_TIMED_OUT;
    }

    if (result == EAI_NONAME || result == EAI_NODATA || result == EAI_FAMILY) {
        return NETHERNET_STATUS_UNREACHABLE;
    }

    if (result != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    for (struct addrinfo *entry = list; entry != NULL && *out_count < capacity; entry = entry->ai_next) {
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

    freeaddrinfo(list);

    return *out_count > 0 ? NETHERNET_STATUS_OK : NETHERNET_STATUS_UNREACHABLE;
}
