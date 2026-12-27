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
 * @file lan_route.c
 * @brief Destination of LAN signaling packets for peers that share the signaling port on this host.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/lan/lan_route.h"

#include <stdbool.h>
#include <string.h>

static bool lan_route_on_this_host(const nethernet_address *destination, const nethernet_address *host_addresses,
                                   const size_t host_count)
{
    if (destination->ip[0] == 127) {
        return true;
    }

    for (size_t index = 0; index < host_count; ++index) {
        if (host_addresses[index].family == NETHERNET_ADDRESS_IPV4 &&
            memcmp(host_addresses[index].ip, destination->ip, 4) == 0) {
            return true;
        }
    }

    return false;
}

nethernet_address nethernet_lan_route(const nethernet_address *destination, const uint16_t local_port,
                                      const nethernet_address *host_addresses, const size_t host_count)
{
    if (destination->family != NETHERNET_ADDRESS_IPV4 || destination->port != local_port ||
        !lan_route_on_this_host(destination, host_addresses, host_count)) {
        return *destination;
    }

    return (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = local_port, .scope_id = 0,
                               .ip = {255, 255, 255, 255}};
}
