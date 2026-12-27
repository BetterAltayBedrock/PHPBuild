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
 * @file interface_addresses.h
 * @brief Unicast addresses of the local network interfaces, used as ICE host candidates.
 */

#ifndef NETHERNET_PLATFORM_NET_INTERFACE_ADDRESSES_INTERFACE_ADDRESSES_H
#define NETHERNET_PLATFORM_NET_INTERFACE_ADDRESSES_INTERFACE_ADDRESSES_H

#include <stddef.h>

#include "nethernet/address.h"
#include "nethernet/status.h"

/**
 * @brief Lists the addresses of interfaces that are up.
 *
 * Loopback, link-local IPv6 and multicast addresses are skipped. Ports are zero.
 *
 * @param family    NETHERNET_ADDRESS_IPV4, NETHERNET_ADDRESS_IPV6, or NETHERNET_ADDRESS_UNSPECIFIED for both.
 * @param out       Destination.
 * @param capacity  Entries available in @p out.
 * @param out_count Receives the entries written; extra addresses are left out.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_interface_addresses_list(nethernet_address_family family, nethernet_address *out,
                                                    size_t capacity, size_t *out_count);

#endif /* NETHERNET_PLATFORM_NET_INTERFACE_ADDRESSES_INTERFACE_ADDRESSES_H */
