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
 * @file name_resolver_unix.c
 * @brief Blocking name resolution with getaddrinfo.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
