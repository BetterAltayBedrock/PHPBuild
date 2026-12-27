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
 * @file ipv6_text.h
 * @brief IPv6 addresses in text, written in the canonical form of RFC 5952.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
