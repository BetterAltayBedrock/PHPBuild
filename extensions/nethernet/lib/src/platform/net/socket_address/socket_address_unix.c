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
 * @file socket_address_unix.c
 * @brief Linux variant of the socket address.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>

#include "platform/net/socket_address/socket_address_os.h"

_Static_assert(sizeof(struct sockaddr_storage) <= sizeof(((nethernet_socket_address *)0)->storage),
               "socket address storage too small");

void nethernet_socket_address_os_set_ipv4(nethernet_socket_address *out_address, const uint8_t ip[4], uint16_t port)
{
    struct sockaddr_in native;
    memset(&native, 0, sizeof(native));
    native.sin_family = AF_INET;
    native.sin_port = htons(port);
    memcpy(&native.sin_addr, ip, 4);
    memset(out_address, 0, sizeof(*out_address));
    memcpy(out_address->storage, &native, sizeof(native));
    out_address->length = (uint32_t)sizeof(native);
}

void nethernet_socket_address_os_set_ipv6(nethernet_socket_address *out_address, const uint8_t ip[16], uint16_t port,
                                          uint32_t scope_id)
{
    struct sockaddr_in6 native;
    memset(&native, 0, sizeof(native));
    native.sin6_family = AF_INET6;
    native.sin6_port = htons(port);
    native.sin6_scope_id = scope_id;
    memcpy(&native.sin6_addr, ip, 16);
    memset(out_address, 0, sizeof(*out_address));
    memcpy(out_address->storage, &native, sizeof(native));
    out_address->length = (uint32_t)sizeof(native);
}

nethernet_status nethernet_socket_address_os_read(const nethernet_socket_address *address,
                                                  nethernet_address *out_address)
{
    sa_family_t family;
    memcpy(&family, address->storage, sizeof(family));
    memset(out_address, 0, sizeof(*out_address));

    if (family == AF_INET && address->length >= sizeof(struct sockaddr_in)) {
        struct sockaddr_in native;
        memcpy(&native, address->storage, sizeof(native));
        out_address->family = NETHERNET_ADDRESS_IPV4;
        out_address->port = ntohs(native.sin_port);
        memcpy(out_address->ip, &native.sin_addr, 4);

        return NETHERNET_STATUS_OK;
    }

    if (family == AF_INET6 && address->length >= sizeof(struct sockaddr_in6)) {
        struct sockaddr_in6 native;
        memcpy(&native, address->storage, sizeof(native));
        out_address->family = NETHERNET_ADDRESS_IPV6;
        out_address->port = ntohs(native.sin6_port);
        out_address->scope_id = native.sin6_scope_id;
        memcpy(out_address->ip, &native.sin6_addr, 16);

        return NETHERNET_STATUS_OK;
    }

    return NETHERNET_STATUS_MALFORMED;
}
