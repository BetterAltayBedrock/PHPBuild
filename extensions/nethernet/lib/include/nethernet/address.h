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
 * @file address.h
 * @brief IPv4 and IPv6 socket addresses and their text form.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_ADDRESS_H
#define NETHERNET_ADDRESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/linkage.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Address family. */
typedef enum nethernet_address_family {
    NETHERNET_ADDRESS_UNSPECIFIED = 0, /**< No address. */
    NETHERNET_ADDRESS_IPV4 = 4,        /**< IPv4. */
    NETHERNET_ADDRESS_IPV6 = 6,        /**< IPv6. */
} nethernet_address_family;

/** @brief IP address and port. */
typedef struct nethernet_address {
    nethernet_address_family family; /**< Family of @ref ip. */
    uint16_t port;                   /**< Port in host byte order. */
    uint32_t scope_id;               /**< IPv6 zone index for link-local addresses; zero otherwise. */
    uint8_t ip[16];                  /**< Address in network byte order; IPv4 uses the first four bytes. */
} nethernet_address;

/** @brief Capacity that always holds the text produced by nethernet_address_format(). */
#define NETHERNET_ADDRESS_TEXT_CAPACITY 64

/**
 * @brief Parses an address in numeric form.
 *
 * Accepts "192.0.2.7:19132", "192.0.2.7", "[2001:db8::1]:19132", "2001:db8::1" and a numeric
 * IPv6 zone such as "[fe80::1%3]:19132". The port is zero when the text has none. Host names are
 * not resolved.
 *
 * @param text        Null-terminated text.
 * @param out_address Receives the address on success.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED or NETHERNET_STATUS_INVALID_ARGUMENT.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_address_parse(const char *text,
                                                                           nethernet_address *out_address);

/**
 * @brief Writes an address as "ip:port" or "[ip]:port", IPv6 in the canonical form of RFC 5952.
 *
 * @param address  Address to format.
 * @param buffer   Destination; receives a null-terminated string.
 * @param capacity Size of @p buffer in bytes.
 * @return Length of the text without the terminator, or zero when @p capacity is too small or the
 *         address is unspecified. On zero the buffer holds an empty string.
 */
NETHERNET_API size_t nethernet_address_format(const nethernet_address *address, char *buffer, size_t capacity);

/**
 * @brief Compares family, IP, port and zone of two addresses.
 *
 * @return True when both describe the same endpoint.
 */
NETHERNET_API bool nethernet_address_equal(const nethernet_address *left, const nethernet_address *right);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_ADDRESS_H */
