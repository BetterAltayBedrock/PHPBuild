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
 * @file dial_relay.c
 * @brief TURN settings of a dial.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "api/dial/dial_relay.h"

#include <string.h>

#include "core/base/container_of.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/secure_zero.h"

nethernet_status nethernet_dial_relay_copy(nethernet_dial_relay *relay, const nethernet_allocator *allocator,
                                           const nethernet_turn_server *servers, const size_t count,
                                           const bool relay_only, const bool service_relays)
{
    memset(relay, 0, sizeof(*relay));

    if (count > NETHERNET_TURN_SERVER_LIMIT || (servers == NULL && count > 0) ||
        (relay_only && count == 0 && !service_relays)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    for (size_t index = 0; index < count; ++index) {
        if (nethernet_relay_server_load(allocator, &servers[index], &relay->servers[index], &relay->profiles[index]) !=
            NETHERNET_STATUS_OK) {
            nethernet_dial_relay_clear(relay);

            return NETHERNET_STATUS_INVALID_ARGUMENT;
        }
    }

    relay->count = count;
    relay->relay_only = relay_only;

    return NETHERNET_STATUS_OK;
}

void nethernet_dial_relay_attach(nethernet_dial_relay *relay, nethernet_runtime *runtime, nethernet_session_port *port)
{
    nethernet_name_resolver *resolver = nethernet_runtime_name_resolver(runtime);

    for (size_t index = 0; index < relay->count && resolver != NULL; ++index) {
        (void)nethernet_session_port_add_relay_server(port, resolver, &relay->servers[index]);
    }
}

static void relay_finish(nethernet_dial_relay *relay)
{
    nethernet_ice_candidate candidate;
    const bool relayed = nethernet_session_port_relayed_candidate(relay->port, &candidate);
    const nethernet_dial_relay_done done = relay->done;
    void *context = relay->context;
    relay->done = NULL;
    nethernet_worker_untrack(relay->worker, &relay->operation);
    nethernet_timer_wheel_cancel(nethernet_worker_timers(relay->worker), &relay->timer);
    nethernet_session_port_watch_candidates(relay->port, NULL, NULL);
    done(context, relayed);
}

static void relay_on_change(void *context)
{
    nethernet_dial_relay *relay = context;
    nethernet_ice_candidate candidate;

    if (relay->done != NULL && nethernet_session_port_relayed_candidate(relay->port, &candidate)) {
        relay_finish(relay);
    }
}

static void relay_timeout(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_dial_relay *relay = context;

    if (relay->done != NULL) {
        relay_finish(relay);
    }
}

static void relay_abort(nethernet_worker_operation *operation)
{
    relay_finish(NETHERNET_CONTAINER_OF(operation, nethernet_dial_relay, operation));
}

void nethernet_dial_relay_wait(nethernet_dial_relay *relay, nethernet_session_port *port, nethernet_worker *worker,
                               const uint64_t timeout_ms, const nethernet_dial_relay_done done, void *context)
{
    relay->port = port;
    relay->worker = worker;
    relay->done = done;
    relay->context = context;
    nethernet_timer_init(&relay->timer, relay_timeout, relay);
    nethernet_ice_candidate candidate;

    if (nethernet_session_port_relayed_candidate(port, &candidate)) {
        relay_finish(relay);

        return;
    }

    nethernet_worker_track(worker, &relay->operation, relay_abort);
    nethernet_session_port_watch_candidates(port, relay_on_change, relay);
    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &relay->timer,
                              nethernet_monotonic_clock_now_ms() + timeout_ms);
}

void nethernet_dial_relay_clear(nethernet_dial_relay *relay)
{
    if (relay->done != NULL) {
        relay->done = NULL;
        nethernet_worker_untrack(relay->worker, &relay->operation);
        nethernet_timer_wheel_cancel(nethernet_worker_timers(relay->worker), &relay->timer);
        nethernet_session_port_watch_candidates(relay->port, NULL, NULL);
    }

    for (size_t index = 0; index < NETHERNET_TURN_SERVER_LIMIT; ++index) {
        nethernet_tls_profile_destroy(relay->profiles[index]);
        relay->profiles[index] = NULL;
    }

    nethernet_secure_zero(relay->servers, sizeof(relay->servers));
    relay->count = 0;
}
