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
 * @file interface_addresses_unix.c
 * @brief Interface addresses through getifaddrs.
 */

#define _GNU_SOURCE

#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>

#include "platform/net/interface_addresses/interface_addresses_os.h"

static bool interface_unix_convert(const struct sockaddr *socket_address, nethernet_address *out)
{
    *out = (nethernet_address){0};

    if (socket_address->sa_family == AF_INET) {
        const struct sockaddr_in *ipv4 = (const struct sockaddr_in *)(const void *)socket_address;
        out->family = NETHERNET_ADDRESS_IPV4;
        memcpy(out->ip, &ipv4->sin_addr, 4);

        return true;
    }

    if (socket_address->sa_family == AF_INET6) {
        const struct sockaddr_in6 *ipv6 = (const struct sockaddr_in6 *)(const void *)socket_address;
        out->family = NETHERNET_ADDRESS_IPV6;
        memcpy(out->ip, &ipv6->sin6_addr, 16);

        return true;
    }

    return false;
}

nethernet_status nethernet_interface_addresses_os_visit(nethernet_interface_address_visitor visitor, void *context)
{
    struct ifaddrs *list = NULL;

    if (getifaddrs(&list) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    for (struct ifaddrs *entry = list; entry != NULL; entry = entry->ifa_next) {
        nethernet_address address;

        if (entry->ifa_addr == NULL || (entry->ifa_flags & IFF_UP) == 0 || (entry->ifa_flags & IFF_LOOPBACK) != 0 ||
            !interface_unix_convert(entry->ifa_addr, &address)) {
            continue;
        }

        if (!visitor(context, &address)) {
            break;
        }
    }

    freeifaddrs(list);

    return NETHERNET_STATUS_OK;
}
