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
 * @file lan_route.h
 * @brief Destination of LAN signaling packets for peers that share the signaling port on this host.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_LAN_LAN_ROUTE_H
#define NETHERNET_SIGNALING_LAN_LAN_ROUTE_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"

/**
 * @brief Chooses where a LAN signaling packet is sent.
 *
 * A game and a server on the same host both bind the LAN port. A packet sent to an address of this host on that port
 * comes back to the sender's own socket, so it goes to the IPv4 broadcast address instead, which every socket bound
 * to the port receives. Other destinations are kept.
 *
 * @param destination    Peer address.
 * @param local_port     Port of the signaling socket.
 * @param host_addresses Addresses of this host's interfaces; ports are ignored.
 * @param host_count     Number of entries in @p host_addresses.
 * @return @p destination, or 255.255.255.255 on @p local_port for a peer on this host that uses @p local_port.
 */
nethernet_address nethernet_lan_route(const nethernet_address *destination, uint16_t local_port,
                                      const nethernet_address *host_addresses, size_t host_count);

#endif /* NETHERNET_SIGNALING_LAN_LAN_ROUTE_H */
