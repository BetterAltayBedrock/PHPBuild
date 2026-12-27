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
 * @file ipv4_text.h
 * @brief IPv4 addresses in dotted-decimal text.
 */

#ifndef NETHERNET_CORE_ADDRESS_IPV4_TEXT_H
#define NETHERNET_CORE_ADDRESS_IPV4_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Parses four decimal octets separated by dots.
 *
 * Octets with leading zeros are rejected because their meaning differs between parsers.
 *
 * @param text   Characters to parse; need not be null-terminated.
 * @param size   Number of characters.
 * @param out_ip Receives the address in network byte order on success.
 * @return True when the whole text is a valid address.
 */
bool nethernet_ipv4_text_parse(const char *text, size_t size, uint8_t out_ip[4]);

/**
 * @brief Writes an address in dotted-decimal form without a terminator.
 *
 * @param ip       Address in network byte order.
 * @param buffer   Destination.
 * @param capacity Size of @p buffer.
 * @return Number of characters written, or zero when they do not fit.
 */
size_t nethernet_ipv4_text_format(const uint8_t ip[4], char *buffer, size_t capacity);

#endif /* NETHERNET_CORE_ADDRESS_IPV4_TEXT_H */
