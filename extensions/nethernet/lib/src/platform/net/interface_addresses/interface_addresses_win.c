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
 * @file interface_addresses_win.c
 * @brief Interface addresses through GetAdaptersAddresses.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <stdlib.h>
#include <string.h>

#include "platform/net/interface_addresses/interface_addresses_os.h"

static bool interface_win_convert(const SOCKADDR *socket_address, nethernet_address *out)
{
    *out = (nethernet_address){0};

    if (socket_address->sa_family == AF_INET) {
        const SOCKADDR_IN *ipv4 = (const void *)socket_address;
        out->family = NETHERNET_ADDRESS_IPV4;
        memcpy(out->ip, &ipv4->sin_addr, 4);

        return true;
    }

    if (socket_address->sa_family == AF_INET6) {
        const SOCKADDR_IN6 *ipv6 = (const void *)socket_address;
        out->family = NETHERNET_ADDRESS_IPV6;
        memcpy(out->ip, &ipv6->sin6_addr, 16);

        return true;
    }

    return false;
}

nethernet_status nethernet_interface_addresses_os_visit(const nethernet_interface_address_visitor visitor,
                                                        void *context)
{
    enum { attempts = 3 };
    const ULONG flags = (ULONG)GAA_FLAG_SKIP_ANYCAST | (ULONG)GAA_FLAG_SKIP_MULTICAST | (ULONG)GAA_FLAG_SKIP_DNS_SERVER;
    ULONG size = 16 * 1024;
    IP_ADAPTER_ADDRESSES *adapters = NULL;
    ULONG result = ERROR_BUFFER_OVERFLOW;

    for (int attempt = 0; attempt < attempts && result == ERROR_BUFFER_OVERFLOW; ++attempt) {
        free(adapters);
        adapters = malloc(size);

        if (adapters == NULL) {
            return NETHERNET_STATUS_OUT_OF_MEMORY;
        }

        result = GetAdaptersAddresses(AF_UNSPEC, flags, NULL, adapters, &size);
    }

    if (result != NO_ERROR) {
        free(adapters);

        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    bool proceed = true;

    for (const IP_ADAPTER_ADDRESSES *adapter = adapters; adapter != NULL && proceed; adapter = adapter->Next) {
        if (adapter->OperStatus != IfOperStatusUp || adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) {
            continue;
        }

        for (const IP_ADAPTER_UNICAST_ADDRESS *unicast = adapter->FirstUnicastAddress; unicast != NULL && proceed;
             unicast = unicast->Next) {
            nethernet_address address;

            if (interface_win_convert(unicast->Address.lpSockaddr, &address)) {
                proceed = visitor(context, &address);
            }
        }
    }

    free(adapters);

    return NETHERNET_STATUS_OK;
}
