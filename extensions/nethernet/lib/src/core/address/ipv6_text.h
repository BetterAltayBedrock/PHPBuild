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
 * @file ipv6_text.h
 * @brief IPv6 addresses in text, written in the canonical form of RFC 5952.
 */

#ifndef NETHERNET_CORE_ADDRESS_IPV6_TEXT_H
#define NETHERNET_CORE_ADDRESS_IPV6_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Parses an IPv6 address without zone, brackets or port.
 *
 * Accepts "::" compression and an embedded IPv4 address in the last 32 bits.
 *
 * @param text   Characters to parse; need not be null-terminated.
 * @param size   Number of characters.
 * @param out_ip Receives the address in network byte order on success.
 * @return True when the whole text is a valid address.
 */
bool nethernet_ipv6_text_parse(const char *text, size_t size, uint8_t out_ip[16]);

/**
 * @brief Writes an address in canonical form without a terminator.
 *
 * Hexadecimal digits are lowercase, the longest run of two or more zero groups becomes "::" and
 * IPv4-mapped addresses use the dotted form for their last 32 bits.
 *
 * @param ip       Address in network byte order.
 * @param buffer   Destination.
 * @param capacity Size of @p buffer.
 * @return Number of characters written, or zero when they do not fit.
 */
size_t nethernet_ipv6_text_format(const uint8_t ip[16], char *buffer, size_t capacity);

#endif /* NETHERNET_CORE_ADDRESS_IPV6_TEXT_H */
