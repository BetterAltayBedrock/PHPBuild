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
 * @file socket_address_os.h
 * @brief Functions each platform variant of the socket address provides.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_SOCKET_ADDRESS_SOCKET_ADDRESS_OS_H
#define NETHERNET_PLATFORM_NET_SOCKET_ADDRESS_SOCKET_ADDRESS_OS_H

#include "platform/net/socket_address/socket_address.h"

/** @brief Fills a platform IPv4 address. */
void nethernet_socket_address_os_set_ipv4(nethernet_socket_address *out_address, const uint8_t ip[4], uint16_t port);

/** @brief Fills a platform IPv6 address. */
void nethernet_socket_address_os_set_ipv6(nethernet_socket_address *out_address, const uint8_t ip[16], uint16_t port,
                                          uint32_t scope_id);

/**
 * @brief Reads a platform address.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_socket_address_os_read(const nethernet_socket_address *address,
                                                  nethernet_address *out_address);

#endif /* NETHERNET_PLATFORM_NET_SOCKET_ADDRESS_SOCKET_ADDRESS_OS_H */
