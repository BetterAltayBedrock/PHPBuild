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
 * @file name_resolver_os.h
 * @brief Blocking system name resolution, run on the resolver thread.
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
