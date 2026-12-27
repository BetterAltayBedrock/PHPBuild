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
 * @file address_compare.h
 * @brief Comparisons of addresses that come from different sources.
 *
 * The zone of an IPv6 address is known for a received datagram only; addresses read from text, DNS or STUN carry
 * none. These comparisons leave it out, unlike nethernet_address_equal().
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
