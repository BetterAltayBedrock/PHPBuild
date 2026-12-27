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
 * @file address_compare.h
 * @brief Comparisons of addresses that come from different sources.
 *
 * The zone of an IPv6 address is known for a received datagram only; addresses read from text, DNS or STUN carry
 * none. These comparisons leave it out, unlike nethernet_address_equal().
 */

#ifndef NETHERNET_CORE_ADDRESS_ADDRESS_COMPARE_H
#define NETHERNET_CORE_ADDRESS_ADDRESS_COMPARE_H

#include <stdbool.h>

#include "nethernet/address.h"

/** @brief Compares family and IP. */
bool nethernet_address_same_ip(const nethernet_address *left, const nethernet_address *right);

/** @brief Compares family and IPv4 address or IPv6 /64 prefix, the addresses one host can pick from. */
bool nethernet_address_same_site(const nethernet_address *left, const nethernet_address *right);

/** @brief Compares family, IP and port. */
bool nethernet_address_same_endpoint(const nethernet_address *left, const nethernet_address *right);

#endif /* NETHERNET_CORE_ADDRESS_ADDRESS_COMPARE_H */
