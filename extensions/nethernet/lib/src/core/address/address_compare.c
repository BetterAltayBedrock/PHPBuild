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
 * @file address_compare.c
 * @brief Comparisons of addresses that come from different sources.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
