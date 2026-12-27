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
 * @file reflexive_probe.h
 * @brief Discovery of the public address of a session port through STUN servers, kept fresh while the port lives.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_SESSION_REFLEXIVE_PROBE_H
#define NETHERNET_API_SESSION_REFLEXIVE_PROBE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"
#include "core/timing/timer.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/worker.h"
#include "transport/ice/ice_server_url.h"
#include "transport/ice/stun_constants.h"

/** @brief Most STUN servers asked per probe; further servers are refused. */
#define NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT 4u

/** @brief Transmissions of one Binding request before the server counts as silent. */
#define NETHERNET_REFLEXIVE_PROBE_ATTEMPTS 5u

/** @brief First retransmission delay; it doubles with every attempt (RFC 8489 section 6.2.1). */
#define NETHERNET_REFLEXIVE_PROBE_RETRANSMIT_MS 500u

/** @brief Delay between refreshes after an answer; it also keeps the NAT binding open. */
#define NETHERNET_REFLEXIVE_PROBE_REFRESH_MS 25000u

/** @brief Delay before a silent or unresolvable server is tried again. */
#define NETHERNET_REFLEXIVE_PROBE_RETRY_MS 60000u

/** @brief Callbacks of a probe; they run on the worker of the probe. */
typedef struct nethernet_reflexive_probe_callbacks {
    /**
     * @brief Transmits a request from the socket being probed.
     *
     * @param context     Value of this structure.
     * @param destination Server address.
     * @param data        Request bytes, valid during the call.
     * @param size        Request size.
     */
    void (*send)(void *context, const nethernet_address *destination, const uint8_t *data, size_t size);

    /**
     * @brief The public address changed.
     *
     * @param context Value of this structure.
     * @param mapped  Address seen by the server that answered last.
     */
    void (*on_mapped)(void *context, const nethernet_address *mapped);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_reflexive_probe_callbacks;

struct nethernet_reflexive_probe;

/** @brief One server of a probe. */
typedef struct nethernet_reflexive_probe_server {
    struct nethernet_reflexive_probe *probe;                    /**< Owner. */
    nethernet_ice_server_url url;                               /**< Host and port. */
    nethernet_name_lookup *lookup;                              /**< Lookup in flight, or null. */
    nethernet_address address;                                  /**< Resolved address. */
    bool resolved;                                              /**< @c address is valid. */
    uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE]; /**< Request in flight. */
    uint32_t attempts;                                          /**< Transmissions of the request in flight. */
    nethernet_timer timer;                                      /**< Retransmission, refresh or retry. */
} nethernet_reflexive_probe_server;

/** @brief Probe embedded in the object that owns the socket. Worker thread only. */
typedef struct nethernet_reflexive_probe {
    nethernet_worker *worker;                                                         /**< Worker of the socket. */
    nethernet_address_family family;                                                  /**< Family of the socket. */
    nethernet_reflexive_probe_callbacks callbacks;                                    /**< Callbacks. */
    nethernet_name_resolver *resolver;                                                /**< Resolver of the host
                                                                                           names. */
    size_t count;                                                                     /**< Servers in use. */
    nethernet_reflexive_probe_server servers[NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT]; /**< Servers. */
    nethernet_address mapped;                                                         /**< Last public address. */
    bool has_mapped;                                                                  /**< @c mapped is valid. */
} nethernet_reflexive_probe;

/**
 * @brief Prepares an idle probe.
 *
 * @param probe     Probe.
 * @param worker    Worker of the socket.
 * @param family    Family of the socket; IPv6 sockets also reach IPv4 servers.
 * @param callbacks Callbacks; copied.
 */
void nethernet_reflexive_probe_init(nethernet_reflexive_probe *probe, nethernet_worker *worker,
                                    nethernet_address_family family,
                                    const nethernet_reflexive_probe_callbacks *callbacks);

/**
 * @brief Adds a server and starts asking it; a server already present is ignored.
 *
 * @param probe    Probe.
 * @param resolver Resolver of host names; must outlive the probe or its lookups.
 * @param server   Server; copied.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_LIMIT_REACHED, NETHERNET_STATUS_CRYPTO_FAILURE, or the statuses of
 *         nethernet_name_lookup_start().
 */
nethernet_status nethernet_reflexive_probe_add(nethernet_reflexive_probe *probe, nethernet_name_resolver *resolver,
                                               const nethernet_ice_server_url *server);

/**
 * @brief Offers a received datagram to the probe.
 *
 * @param probe  Probe.
 * @param source Sender address.
 * @param data   Datagram.
 * @param size   Its size.
 * @return True when the datagram answered a request of the probe and was consumed.
 */
bool nethernet_reflexive_probe_receive(nethernet_reflexive_probe *probe, const nethernet_address *source,
                                       const uint8_t *data, size_t size);

/**
 * @brief Cancels the lookups and timers; the probe can be discarded afterwards.
 *
 * @param probe Probe.
 */
void nethernet_reflexive_probe_stop(nethernet_reflexive_probe *probe);

#endif /* NETHERNET_API_SESSION_REFLEXIVE_PROBE_H */
