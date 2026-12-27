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
 * @file interface_addresses.h
 * @brief Unicast addresses of the local network interfaces, used as ICE host candidates.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
