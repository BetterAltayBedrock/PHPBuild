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
 * @file interface_addresses_unix.c
 * @brief Interface addresses through getifaddrs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
