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
 * @file name_resolver_os.h
 * @brief Blocking system name resolution, run on the resolver thread.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_NAME_RESOLVER_NAME_RESOLVER_OS_H
#define NETHERNET_PLATFORM_RUNTIME_NAME_RESOLVER_NAME_RESOLVER_OS_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"

/**
 * @brief Resolves a host name to its IPv4 and IPv6 addresses for TCP or UDP.
 *
 * @param host          Host name, terminated.
 * @param port          Port placed in every address.
 * @param out_addresses Receives the addresses in the order the system prefers.
 * @param capacity      Entries available in @p out_addresses.
 * @param out_count     Receives the number of addresses.
 * @return NETHERNET_STATUS_OK with at least one address, NETHERNET_STATUS_UNREACHABLE when the name has no address,
 *         NETHERNET_STATUS_TIMED_OUT for a temporary failure or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_name_resolver_os_lookup(const char *host, uint16_t port, nethernet_address *out_addresses,
                                                   size_t capacity, size_t *out_count);

#endif /* NETHERNET_PLATFORM_RUNTIME_NAME_RESOLVER_NAME_RESOLVER_OS_H */
