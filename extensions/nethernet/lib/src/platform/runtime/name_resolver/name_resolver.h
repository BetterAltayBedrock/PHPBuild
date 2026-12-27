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
 * @file name_resolver.h
 * @brief Resolves host names on a helper thread and reports to the requesting worker.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_NAME_RESOLVER_NAME_RESOLVER_H
#define NETHERNET_PLATFORM_RUNTIME_NAME_RESOLVER_NAME_RESOLVER_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/runtime/worker.h"

#define NETHERNET_NAME_LOOKUP_ADDRESS_LIMIT 8u   /**< Most addresses reported per lookup. */
#define NETHERNET_NAME_LOOKUP_HOST_LIMIT    253u /**< Longest host name accepted. */

/** @brief Resolver with one helper thread that runs the blocking system lookups in order. */
typedef struct nethernet_name_resolver nethernet_name_resolver;

/** @brief Lookup in progress. */
typedef struct nethernet_name_lookup nethernet_name_lookup;

/**
 * @brief Receives the outcome on the requesting worker; the lookup is gone when it returns.
 *
 * @param context   Value given to nethernet_name_lookup_start().
 * @param status    NETHERNET_STATUS_OK, NETHERNET_STATUS_UNREACHABLE for unknown names, NETHERNET_STATUS_TIMED_OUT for
 * a
 *                  temporary failure, NETHERNET_STATUS_CLOSED when the resolver is destroyed first, or
 *                  NETHERNET_STATUS_SYSTEM_FAILURE.
 * @param addresses Addresses with the requested port, distinct, in preference order; null on failure.
 * @param count     Number of addresses.
 */
typedef void (*nethernet_name_lookup_handler)(void *context, nethernet_status status,
                                              const nethernet_address *addresses, size_t count);

/**
 * @brief Creates a resolver and starts its thread.
 *
 * @param allocator    Thread-safe provider; must outlive the resolver.
 * @param out_resolver Receives the resolver.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_name_resolver_create(const nethernet_allocator *allocator,
                                                nethernet_name_resolver **out_resolver);

/**
 * @brief Stops the thread after its current lookup; queued lookups complete with NETHERNET_STATUS_CLOSED on their
 * workers, which must still be running. Null is ignored.
 *
 * @param resolver Resolver.
 */
void nethernet_name_resolver_destroy(nethernet_name_resolver *resolver);

/**
 * @brief Resolves a host name or parses an address literal. Worker thread only.
 *
 * The handler always runs later on @p worker, never inside this call.
 *
 * @param resolver   Resolver.
 * @param worker     Worker that receives the outcome.
 * @param host       Host name or IPv4 or IPv6 literal; copied.
 * @param port       Port placed in the addresses.
 * @param handler    Outcome consumer, called once unless the lookup is cancelled.
 * @param context    Argument of @p handler.
 * @param out_lookup Receives the lookup.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
nethernet_status nethernet_name_lookup_start(nethernet_name_resolver *resolver, nethernet_worker *worker,
                                             const char *host, uint16_t port, nethernet_name_lookup_handler handler,
                                             void *context, nethernet_name_lookup **out_lookup);

/**
 * @brief Abandons a lookup; its handler is not called. Requesting worker only, before the handler ran.
 *
 * @param lookup Lookup.
 */
void nethernet_name_lookup_cancel(nethernet_name_lookup *lookup);

/**
 * @brief Picks the first resolved address a socket of a family can reach.
 *
 * @param addresses Resolved addresses.
 * @param count     Number of addresses.
 * @param family    Family of the socket; an IPv6 socket is dual-stack and reaches both families.
 * @return The address, or null when none fits.
 */
const nethernet_address *nethernet_name_lookup_pick(const nethernet_address *addresses, size_t count,
                                                    nethernet_address_family family);

#endif /* NETHERNET_PLATFORM_RUNTIME_NAME_RESOLVER_NAME_RESOLVER_H */
