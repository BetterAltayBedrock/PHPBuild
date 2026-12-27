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
 * @file dial_relay.h
 * @brief TURN settings of a dial: copies of the servers, their use on the dial's port and the bounded wait for an
 * allocation before an offer that carries every candidate.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_DIAL_DIAL_RELAY_H
#define NETHERNET_API_DIAL_DIAL_RELAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/relay.h"
#include "nethernet/runtime.h"
#include "nethernet/status.h"
#include "api/session/session_port.h"
#include "core/timing/timer.h"
#include "platform/runtime/worker.h"
#include "transport/turn/relay_server.h"

/** @brief Longest wait for an allocation before an endpoint offer leaves without a relayed candidate. */
#define NETHERNET_DIAL_RELAY_WAIT_MS 10000u

/**
 * @brief Reports the end of a wait.
 *
 * @param context Value given to nethernet_dial_relay_wait().
 * @param relayed True when the port has a relayed candidate.
 */
typedef void (*nethernet_dial_relay_done)(void *context, bool relayed);

/** @brief Relay settings of one dial, embedded in its job. */
typedef struct nethernet_dial_relay {
    nethernet_relay_server servers[NETHERNET_TURN_SERVER_LIMIT];  /**< Copies of the configured servers. */
    nethernet_tls_profile *profiles[NETHERNET_TURN_SERVER_LIMIT]; /**< Profiles of the servers with their own
                                                                       authorities. */
    size_t count;                                                 /**< Servers used. */
    bool relay_only;                                              /**< Only the relayed candidate is used. */
    nethernet_session_port *port;                                 /**< Port waited on, or null. */
    nethernet_worker *worker;                                     /**< Worker of the port. */
    nethernet_timer timer;                                        /**< End of the wait. */
    nethernet_worker_operation operation;                         /**< Ends the wait with the runtime. */
    nethernet_dial_relay_done done;                               /**< Receiver of the outcome, or null when not
                                                                       waiting. */
    void *context;                                                /**< Argument of @c done. */
} nethernet_dial_relay;

/**
 * @brief Copies and checks the TURN settings of a dial configuration.
 *
 * @param relay          Settings to fill.
 * @param allocator      Provider of the TLS profiles of "turns:" servers with their own authorities.
 * @param servers        Configured servers, or null.
 * @param count          Their number.
 * @param relay_only     The dial uses only relayed candidates.
 * @param service_relays The signaling service supplies TURN servers, so @p relay_only needs none configured.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_INVALID_ARGUMENT.
 */
nethernet_status nethernet_dial_relay_copy(nethernet_dial_relay *relay, const nethernet_allocator *allocator,
                                           const nethernet_turn_server *servers, size_t count, bool relay_only,
                                           bool service_relays);

/**
 * @brief Gives the servers to the dial's port. Worker thread only.
 *
 * @param relay   Settings.
 * @param runtime Runtime of the dial.
 * @param port    Port of the dial.
 */
void nethernet_dial_relay_attach(nethernet_dial_relay *relay, nethernet_runtime *runtime, nethernet_session_port *port);

/**
 * @brief Waits until the port has a relayed candidate or the time runs out; @p done runs once, possibly before this
 * call returns. Takes the candidate watcher of the port while waiting. Worker thread only.
 *
 * @param relay      Settings.
 * @param port       Port of the dial.
 * @param worker     Worker of the port.
 * @param timeout_ms Longest wait.
 * @param done       Receiver of the outcome.
 * @param context    Argument of @p done.
 */
void nethernet_dial_relay_wait(nethernet_dial_relay *relay, nethernet_session_port *port, nethernet_worker *worker,
                               uint64_t timeout_ms, nethernet_dial_relay_done done, void *context);

/**
 * @brief Stops a wait without reporting it and erases the credentials.
 *
 * @param relay Settings.
 */
void nethernet_dial_relay_clear(nethernet_dial_relay *relay);

#endif /* NETHERNET_API_DIAL_DIAL_RELAY_H */
