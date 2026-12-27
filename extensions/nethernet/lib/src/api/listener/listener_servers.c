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
 * @file listener_servers.c
 * @brief STUN and TURN servers of the session ports of a listener.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "api/listener/listener_record.h"
#include "api/session/reflexive_probe.h"
#include "api/session/relay_link.h"
#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/secure_zero.h"

/* Carries servers to one slot; freed by its own run, after erasing the relay credentials. */
typedef struct listener_servers_task {
    nethernet_worker_task task;
    nethernet_listener_slot *slot;
    size_t stun_count;
    nethernet_ice_server_url stun[NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT];
    size_t relay_count;
    nethernet_relay_server relays[NETHERNET_RELAY_SERVER_LIMIT];
} listener_servers_task;

static void servers_add(nethernet_listener *listener, nethernet_listener_slot *slot,
                        const nethernet_ice_server_url *stun, const size_t stun_count,
                        const nethernet_relay_server *relays, const size_t relay_count)
{
    nethernet_name_resolver *resolver = nethernet_runtime_name_resolver(listener->runtime);

    for (size_t index = 0; index < stun_count && resolver != NULL; ++index) {
        (void)nethernet_session_port_add_stun_server(slot->port, resolver, &stun[index]);
    }

    for (size_t index = 0; index < relay_count && resolver != NULL; ++index) {
        (void)nethernet_session_port_add_relay_server(slot->port, resolver, &relays[index]);
    }
}

void nethernet_listener_servers_start_slot(nethernet_listener *listener, nethernet_listener_slot *slot)
{
    servers_add(listener, slot, listener->stun_servers, listener->config.stun_server_count, listener->relay_servers,
                listener->config.turn_server_count);
}

static void servers_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    listener_servers_task *carrier = NETHERNET_CONTAINER_OF(task, listener_servers_task, task);
    nethernet_listener *listener = carrier->slot->listener;

    if (carrier->slot->port != NULL && nethernet_atomic_u32_load(&listener->close_requested) == 0) {
        servers_add(listener, carrier->slot, carrier->stun, carrier->stun_count, carrier->relays, carrier->relay_count);
    }

    nethernet_secure_zero(carrier->relays, sizeof(carrier->relays));
    nethernet_release(listener->allocator, carrier, sizeof(*carrier));
    nethernet_listener_release(listener);
}

void nethernet_listener_servers_share(nethernet_listener *listener, const nethernet_ice_server_url *stun,
                                      size_t stun_count, const nethernet_relay_server *relays, size_t relay_count)
{
    stun_count = stun_count < NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT ? stun_count
                                                                     : NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT;
    relay_count = relay_count < NETHERNET_RELAY_SERVER_LIMIT ? relay_count : NETHERNET_RELAY_SERVER_LIMIT;

    for (uint32_t index = 0; index < listener->slot_count; ++index) {
        listener_servers_task *carrier =
            nethernet_allocate_zeroed(listener->allocator, sizeof(*carrier), _Alignof(listener_servers_task));

        if (carrier == NULL) {
            return;
        }

        carrier->task.run = servers_run;
        carrier->slot = &listener->slots[index];
        carrier->stun_count = stun_count;
        carrier->relay_count = relay_count;
        memcpy(carrier->stun, stun, stun_count * sizeof(nethernet_ice_server_url));
        memcpy(carrier->relays, relays, relay_count * sizeof(nethernet_relay_server));
        nethernet_atomic_u32_fetch_add(&listener->references, 1);
        nethernet_worker_post(carrier->slot->worker, &carrier->task);
    }
}
