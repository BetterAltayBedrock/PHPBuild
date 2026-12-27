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
 * @file socket_address_os.h
 * @brief Functions each platform variant of the socket address provides.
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
