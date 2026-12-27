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
 * @file address_compare.c
 * @brief Comparisons of addresses that come from different sources.
 */

#include "core/address/address_compare.h"

#include <string.h>

bool nethernet_address_same_site(const nethernet_address *left, const nethernet_address *right)
{
    return left->family == right->family &&
           memcmp(left->ip, right->ip, left->family == NETHERNET_ADDRESS_IPV4 ? 4 : 8) == 0;
}

bool nethernet_address_same_ip(const nethernet_address *left, const nethernet_address *right)
{
    return left->family == right->family &&
           memcmp(left->ip, right->ip, left->family == NETHERNET_ADDRESS_IPV4 ? 4 : 16) == 0;
}

bool nethernet_address_same_endpoint(const nethernet_address *left, const nethernet_address *right)
{
    return left->port == right->port && nethernet_address_same_ip(left, right);
}
