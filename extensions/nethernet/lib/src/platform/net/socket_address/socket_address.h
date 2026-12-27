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
 * @file socket_address.h
 * @brief Conversion between nethernet_address and the operating system socket address.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_SOCKET_ADDRESS_SOCKET_ADDRESS_H
#define NETHERNET_PLATFORM_NET_SOCKET_ADDRESS_SOCKET_ADDRESS_H

#include <stdalign.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"

/** @brief Storage large and aligned enough for any platform socket address. */
typedef struct nethernet_socket_address {
    alignas(8) uint8_t storage[128]; /**< Platform sockaddr structure. */
    uint32_t length;                 /**< Bytes of @ref storage in use. */
} nethernet_socket_address;

/**
 * @brief Builds the platform address for a socket of a given family.
 *
 * An IPv4 address sent from an IPv6 socket is converted to its IPv4-mapped IPv6 form.
 *
 * @param address       Address to convert.
 * @param socket_family Family of the socket that will use the address.
 * @param out_address   Receives the platform address.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_INVALID_ARGUMENT when the families cannot be combined.
 */
nethernet_status nethernet_socket_address_from_address(const nethernet_address *address,
                                                       nethernet_address_family socket_family,
                                                       nethernet_socket_address *out_address);

/**
 * @brief Converts a platform address; IPv4-mapped IPv6 addresses become IPv4.
 *
 * @param address     Platform address.
 * @param out_address Receives the converted address.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED for an unsupported family.
 */
nethernet_status nethernet_socket_address_to_address(const nethernet_socket_address *address,
                                                     nethernet_address *out_address);

#endif /* NETHERNET_PLATFORM_NET_SOCKET_ADDRESS_SOCKET_ADDRESS_H */
