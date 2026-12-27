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
 * @file interface_addresses.c
 * @brief Unicast addresses of the local network interfaces.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/net/interface_addresses/interface_addresses.h"

#include <string.h>

#include "platform/net/interface_addresses/interface_addresses_os.h"

typedef struct interface_collection {
    nethernet_address_family family;
    nethernet_address *out;
    size_t capacity;
    size_t count;
} interface_collection;

static bool interface_addresses_usable(const nethernet_address *address)
{
    if (address->family == NETHERNET_ADDRESS_IPV4) {
        return address->ip[0] != 127 && address->ip[0] != 0 && address->ip[0] < 224;
    }

    const bool link_local = address->ip[0] == 0xfe && (address->ip[1] & 0xc0u) == 0x80u;
    const bool multicast = address->ip[0] == 0xff;
    static const uint8_t loopback_address[16] = {[15] = 1};
    const bool loopback = memcmp(address->ip, loopback_address, sizeof(loopback_address)) == 0;

    return !link_local && !multicast && !loopback;
}

static bool interface_addresses_collect(void *context, const nethernet_address *address)
{
    interface_collection *collection = context;

    if ((collection->family != NETHERNET_ADDRESS_UNSPECIFIED && address->family != collection->family) ||
        !interface_addresses_usable(address)) {
        return true;
    }

    for (size_t index = 0; index < collection->count; ++index) {
        if (nethernet_address_equal(&collection->out[index], address)) {
            return true;
        }
    }

    if (collection->count == collection->capacity) {
        return false;
    }

    collection->out[collection->count++] = *address;

    return true;
}

nethernet_status nethernet_interface_addresses_list(const nethernet_address_family family, nethernet_address *out,
                                                    const size_t capacity, size_t *out_count)
{
    interface_collection collection = {.family = family, .out = out, .capacity = capacity, .count = 0};
    const nethernet_status status = nethernet_interface_addresses_os_visit(interface_addresses_collect, &collection);
    *out_count = collection.count;

    return status;
}
