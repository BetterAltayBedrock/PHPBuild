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
 * @file lan_route.h
 * @brief Destination of LAN signaling packets for peers that share the signaling port on this host.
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
