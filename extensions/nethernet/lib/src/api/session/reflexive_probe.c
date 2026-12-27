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
 * @file reflexive_probe.c
 * @brief Discovery of the public address of a session port through STUN servers.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "api/session/reflexive_probe.h"

#include <string.h>

#include "core/address/address_compare.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/random.h"
#include "transport/ice/stun_binding.h"

static void probe_arm(nethernet_reflexive_probe_server *server, const uint64_t delay_ms)
{
    nethernet_timer_wheel *timers = nethernet_worker_timers(server->probe->worker);
    nethernet_timer_wheel_cancel(timers, &server->timer);
    nethernet_timer_wheel_arm(timers, &server->timer, nethernet_monotonic_clock_now_ms() + delay_ms);
}

static void probe_transmit(nethernet_reflexive_probe_server *server)
{
    uint8_t request[NETHERNET_STUN_BINDING_REQUEST_SIZE];

    if (server->attempts == 0 &&
        nethernet_random_fill(server->transaction_id, sizeof(server->transaction_id)) != NETHERNET_STATUS_OK) {
        probe_arm(server, NETHERNET_REFLEXIVE_PROBE_RETRY_MS);

        return;
    }

    ++server->attempts;
    (void)nethernet_stun_binding_request_write(server->transaction_id, request);
    server->probe->callbacks.send(server->probe->callbacks.context, &server->address, request, sizeof(request));
    probe_arm(server, (uint64_t)NETHERNET_REFLEXIVE_PROBE_RETRANSMIT_MS << (server->attempts - 1));
}

static void probe_start_lookup(nethernet_reflexive_probe_server *server);

static void probe_on_lookup(void *context, const nethernet_status status, const nethernet_address *addresses,
                            const size_t count)
{
    nethernet_reflexive_probe_server *server = context;
    const nethernet_reflexive_probe *probe = server->probe;
    server->lookup = NULL;
    const nethernet_address *chosen =
        status == NETHERNET_STATUS_OK ? nethernet_name_lookup_pick(addresses, count, probe->family) : NULL;

    if (chosen == NULL) {
        probe_arm(server, NETHERNET_REFLEXIVE_PROBE_RETRY_MS);

        return;
    }

    server->address = *chosen;
    server->resolved = true;
    server->attempts = 0;
    probe_transmit(server);
}

static void probe_start_lookup(nethernet_reflexive_probe_server *server)
{
    server->resolved = false;

    if (nethernet_name_lookup_start(server->probe->resolver, server->probe->worker, server->url.host, server->url.port,
                                    probe_on_lookup, server, &server->lookup) != NETHERNET_STATUS_OK) {
        server->lookup = NULL;
        probe_arm(server, NETHERNET_REFLEXIVE_PROBE_RETRY_MS);
    }
}

static void probe_timer(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_reflexive_probe_server *server = context;

    if (!server->resolved) {
        probe_start_lookup(server);
    } else if (server->attempts < NETHERNET_REFLEXIVE_PROBE_ATTEMPTS) {
        probe_transmit(server);
    } else {
        server->attempts = 0;
        server->resolved = false;
        probe_arm(server, NETHERNET_REFLEXIVE_PROBE_RETRY_MS);
    }
}

void nethernet_reflexive_probe_init(nethernet_reflexive_probe *probe, nethernet_worker *worker,
                                    const nethernet_address_family family,
                                    const nethernet_reflexive_probe_callbacks *callbacks)
{
    memset(probe, 0, sizeof(*probe));
    probe->worker = worker;
    probe->family = family;
    probe->callbacks = *callbacks;
}

nethernet_status nethernet_reflexive_probe_add(nethernet_reflexive_probe *probe, nethernet_name_resolver *resolver,
                                               const nethernet_ice_server_url *server)
{
    for (size_t index = 0; index < probe->count; ++index) {
        const nethernet_ice_server_url *known = &probe->servers[index].url;

        if (known->port == server->port && strcmp(known->host, server->host) == 0) {
            return NETHERNET_STATUS_OK;
        }
    }

    if (probe->count == NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT || resolver == NULL) {
        return resolver == NULL ? NETHERNET_STATUS_INVALID_ARGUMENT : NETHERNET_STATUS_LIMIT_REACHED;
    }

    if (nethernet_crypto_library_acquire() != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    probe->resolver = resolver;
    nethernet_reflexive_probe_server *entry = &probe->servers[probe->count];
    memset(entry, 0, sizeof(*entry));
    entry->probe = probe;
    entry->url = *server;
    nethernet_timer_init(&entry->timer, probe_timer, entry);
    const nethernet_status status = nethernet_name_lookup_start(resolver, probe->worker, entry->url.host,
                                                                entry->url.port, probe_on_lookup, entry,
                                                                &entry->lookup);

    if (status == NETHERNET_STATUS_OK) {
        ++probe->count;
    }

    return status;
}

bool nethernet_reflexive_probe_receive(nethernet_reflexive_probe *probe, const nethernet_address *source,
                                       const uint8_t *data, const size_t size)
{
    if (probe->count == 0 || !nethernet_stun_binding_is_response(data, size)) {
        return false;
    }

    for (size_t index = 0; index < probe->count; ++index) {
        nethernet_reflexive_probe_server *server = &probe->servers[index];
        nethernet_address mapped;

        if (!server->resolved || server->attempts == 0 || !nethernet_address_same_endpoint(source, &server->address)) {
            continue;
        }

        const nethernet_status status = nethernet_stun_binding_response_read(data, size, server->transaction_id,
                                                                             &mapped);

        if (status == NETHERNET_STATUS_INVALID_ARGUMENT || status == NETHERNET_STATUS_MALFORMED) {
            continue;
        }

        server->attempts = 0;
        probe_arm(server,
                  status == NETHERNET_STATUS_OK ? NETHERNET_REFLEXIVE_PROBE_REFRESH_MS
                                                : NETHERNET_REFLEXIVE_PROBE_RETRY_MS);

        if (status == NETHERNET_STATUS_OK &&
            (!probe->has_mapped || !nethernet_address_same_endpoint(&mapped, &probe->mapped))) {
            probe->mapped = mapped;
            probe->has_mapped = true;
            probe->callbacks.on_mapped(probe->callbacks.context, &probe->mapped);
        }

        return true;
    }

    return false;
}

void nethernet_reflexive_probe_stop(nethernet_reflexive_probe *probe)
{
    for (size_t index = 0; index < probe->count; ++index) {
        nethernet_reflexive_probe_server *server = &probe->servers[index];

        if (server->lookup != NULL) {
            nethernet_name_lookup_cancel(server->lookup);
            server->lookup = NULL;
        }

        nethernet_timer_wheel_cancel(nethernet_worker_timers(probe->worker), &server->timer);
    }

    probe->count = 0;
}
