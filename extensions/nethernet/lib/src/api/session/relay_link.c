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
 * @file relay_link.c
 * @brief TURN allocation of a session port.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "api/session/relay_link.h"

#include <string.h>

#include "core/address/address_compare.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/tcp_stream/tcp_stream.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/secure_zero.h"
#include "security/tls/tls_stream.h"

static void link_arm(nethernet_relay_link *link, const uint64_t deadline_ms)
{
    nethernet_timer_wheel *timers = nethernet_worker_timers(link->worker);
    nethernet_timer_wheel_cancel(timers, &link->timer);

    if (deadline_ms != UINT64_MAX) {
        nethernet_timer_wheel_arm(timers, &link->timer, deadline_ms);
    }
}

static void link_schedule_client(nethernet_relay_link *link)
{
    const uint64_t now_ms = nethernet_monotonic_clock_now_ms();

    if (link->failed || link->connection.dtls_failed) {
        link_arm(link, now_ms);
    } else if (link->client != NULL) {
        uint64_t deadline_ms = nethernet_turn_client_poll(link->client, now_ms);

        if (link->connection.dtls != NULL) {
            const uint64_t record_ms = nethernet_dtls_transport_poll(link->connection.dtls, now_ms);

            deadline_ms = record_ms < deadline_ms ? record_ms : deadline_ms;
        }

        link_arm(link, link->connection.dtls_failed ? now_ms : deadline_ms);
    }
}

/* While the DTLS handshake runs the timer serves its retransmissions and its deadline. */
static void link_schedule_handshake(nethernet_relay_link *link, const uint64_t now_ms)
{
    const uint64_t flight_ms = nethernet_dtls_transport_poll(link->connection.dtls, now_ms);
    const uint64_t deadline_ms = link->connection.connect_deadline_ms;

    if (link->connection.dtls_failed) {
        link_arm(link, now_ms);
    } else if (link->connection.connecting) {
        link_arm(link, flight_ms < deadline_ms ? flight_ms : deadline_ms);
    } else {
        link_schedule_client(link);
    }
}

static void link_close_dtls(nethernet_relay_link *link)
{
    nethernet_dtls_transport_destroy(link->connection.dtls);
    link->connection.dtls = NULL;
    link->connection.dtls_failed = false;
    link->connection.connecting = link->connection.open && link->connection.connecting;
}

static void link_client_send(void *context, const uint8_t *data, const size_t size)
{
    const nethernet_relay_link *link = context;

    if (link->connection.dtls != NULL) {
        /* A record that cannot be sent is lost, as a datagram would be. */
        (void)nethernet_dtls_transport_send(link->connection.dtls, data, size);
    } else if (link->connection.open) {
        /* A full queue drops the message, as a datagram socket would. */
        (void)nethernet_byte_stream_write(link->connection.stream, data, size);
    } else if (link->servers[link->active].url.transport == NETHERNET_ICE_TRANSPORT_UDP) {
        link->callbacks.send(link->callbacks.context, &link->server_address, data, size);
    }
}

static void link_close_stream(nethernet_relay_link *link)
{
    if (link->connection.open) {
        link->connection.open = false;
        link->connection.connecting = false;
        nethernet_byte_stream_close(link->connection.stream);
    }
}

static void link_client_state(void *context, const nethernet_turn_client_state state, const nethernet_status reason)
{
    (void)reason;
    nethernet_relay_link *link = context;
    const bool was_ready = link->ready;
    link->ready = state == NETHERNET_TURN_CLIENT_READY;

    if (link->ready) {
        link->retry_ms = NETHERNET_RELAY_RETRY_MIN_MS;
        link->round_failures = 0;
    }

    if (state == NETHERNET_TURN_CLIENT_FAILED) {
        link->failed = true;
    }

    if (link->ready || was_ready) {
        link->callbacks.on_change(link->callbacks.context);
    }
}

static void link_client_data(void *context, const nethernet_address *peer, const uint8_t *data, const size_t size)
{
    const nethernet_relay_link *link = context;
    link->callbacks.on_data(link->callbacks.context, peer, data, size);
}

static void link_wait_next_server(nethernet_relay_link *link)
{
    link->active = (link->active + 1u) % link->server_count;
    ++link->round_failures;

    /* The other servers of the round are tried at once; the wait grows only when all of them failed. */
    if (link->round_failures < link->server_count) {
        link_arm(link, nethernet_monotonic_clock_now_ms());

        return;
    }

    link->round_failures = 0;
    link_arm(link, nethernet_monotonic_clock_now_ms() + link->retry_ms);
    link->retry_ms = link->retry_ms >= NETHERNET_RELAY_RETRY_MAX_MS / 2u ? NETHERNET_RELAY_RETRY_MAX_MS
                                                                         : link->retry_ms * 2u;
}

/* Returns the profile that verifies a TLS or DTLS server, creating the one for the system authorities on first
   use. */
static const nethernet_tls_profile *link_tls_profile(nethernet_relay_link *link, const nethernet_relay_server *server)
{
    if (server->tls != NULL) {
        return server->tls;
    }

    if (server->url.transport == NETHERNET_ICE_TRANSPORT_DTLS) {
        if (link->connection.system_dtls == NULL) {
            (void)nethernet_tls_profile_create_datagram_client(link->allocator, NULL, 0, &link->connection.system_dtls);
        }

        return link->connection.system_dtls;
    }

    if (link->connection.system_tls == NULL) {
        (void)nethernet_tls_profile_create_client(link->allocator, NULL, 0, &link->connection.system_tls);
    }

    return link->connection.system_tls;
}

static void link_start_client(nethernet_relay_link *link)
{
    static const nethernet_turn_client_callbacks callbacks = {
        .send = link_client_send,
        .on_state = link_client_state,
        .on_data = link_client_data,
        .context = NULL,
    };
    nethernet_turn_client_callbacks bound = callbacks;
    bound.context = link;
    const nethernet_relay_server *server = &link->servers[link->active];
    nethernet_status status =
        nethernet_turn_client_create(link->allocator, server->username, server->password, &bound, &link->client);

    if (status == NETHERNET_STATUS_OK) {
        if (link->connection.open) {
            nethernet_turn_client_use_stream(link->client);
        }

        status = nethernet_turn_client_start(link->client, nethernet_monotonic_clock_now_ms());
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_turn_client_destroy(link->client);
        link->client = NULL;

        if (link->connection.dtls != NULL) {
            /* The transport is the caller; the timer drops it and moves to the next server. */
            link->connection.dtls_failed = true;
            link_arm(link, nethernet_monotonic_clock_now_ms());

            return;
        }

        link_close_stream(link);
        link_wait_next_server(link);

        return;
    }

    link_schedule_client(link);
}

static void link_dtls_send(void *context, const uint8_t *data, const size_t size)
{
    const nethernet_relay_link *link = context;

    link->callbacks.send(link->callbacks.context, &link->server_address, data, size);
}

static void link_dtls_data(void *context, const uint8_t *data, const size_t size)
{
    const nethernet_relay_link *link = context;

    if (link->client != NULL && !link->failed) {
        (void)nethernet_turn_client_receive(link->client, data, size, nethernet_monotonic_clock_now_ms());
    }
}

static void link_dtls_state(void *context, const nethernet_dtls_state state, const nethernet_status reason)
{
    (void)reason;
    nethernet_relay_link *link = context;

    if (state == NETHERNET_DTLS_STATE_CONNECTED) {
        link->connection.connecting = false;
        link_start_client(link);
    } else if (state != NETHERNET_DTLS_STATE_HANDSHAKING) {
        link->connection.dtls_failed = true;
    }
}

/* Starts the DTLS handshake with a "turns:" server reached over UDP. */
static void link_connect_dtls(nethernet_relay_link *link)
{
    static const nethernet_dtls_transport_callbacks callbacks = {
        .send = link_dtls_send,
        .on_data = link_dtls_data,
        .on_state = link_dtls_state,
        .context = NULL,
    };
    nethernet_dtls_transport_callbacks bound = callbacks;
    const nethernet_relay_server *server = &link->servers[link->active];
    const nethernet_tls_profile *profile = link_tls_profile(link, server);
    const uint64_t now_ms = nethernet_monotonic_clock_now_ms();

    bound.context = link;

    if (profile == NULL ||
        nethernet_dtls_transport_create_for_server(link->allocator, profile, NETHERNET_DTLS_ROLE_CLIENT,
                                                   server->url.host, &bound, &link->connection.dtls) !=
        NETHERNET_STATUS_OK) {
        link_wait_next_server(link);

        return;
    }

    link->connection.connecting = true;
    link->connection.connect_deadline_ms = now_ms + NETHERNET_RELAY_CONNECT_TIMEOUT_MS;
    nethernet_dtls_transport_start(link->connection.dtls, now_ms);
    link_schedule_handshake(link, now_ms);
}

static void link_stream_connected(void *context)
{
    nethernet_relay_link *link = context;
    link->connection.connecting = false;
    nethernet_turn_stream_framer_init(&link->connection.framer);
    link_start_client(link);
}

static void link_stream_message(void *context, const uint8_t *data, const size_t size)
{
    const nethernet_relay_link *link = context;

    if (link->client != NULL && !link->failed) {
        (void)nethernet_turn_client_receive(link->client, data, size, nethernet_monotonic_clock_now_ms());
    }
}

static void link_stream_data(void *context, const uint8_t *data, const size_t size)
{
    nethernet_relay_link *link = context;

    if (nethernet_turn_stream_framer_feed(&link->connection.framer, data, size, link_stream_message, link) !=
        NETHERNET_STATUS_OK) {
        link->failed = true;
    }

    link_schedule_client(link);
}

/* The stream is released when this returns; the timer drops the client and moves to the next server. */
static void link_stream_closed(void *context, const nethernet_status reason)
{
    (void)reason;
    nethernet_relay_link *link = context;
    const bool was_ready = link->ready;
    link->connection.open = false;
    link->connection.connecting = false;
    link->ready = false;

    if (link->client == NULL) {
        link_wait_next_server(link);

        return;
    }

    link->failed = true;
    link_arm(link, nethernet_monotonic_clock_now_ms());

    if (was_ready) {
        link->callbacks.on_change(link->callbacks.context);
    }
}

static void link_connect(nethernet_relay_link *link)
{
    static const nethernet_tcp_stream_events events = {
        .on_connected = link_stream_connected,
        .on_data = link_stream_data,
        .on_closed = link_stream_closed,
    };
    const nethernet_relay_server *server = &link->servers[link->active];
    nethernet_event_loop *loop = nethernet_worker_loop(link->worker);
    nethernet_status status = NETHERNET_STATUS_CRYPTO_FAILURE;

    if (server->url.transport == NETHERNET_ICE_TRANSPORT_TCP) {
        nethernet_tcp_stream *tcp = NULL;
        status = nethernet_tcp_stream_connect(loop, &link->server_address, &events, link, &tcp);
        link->connection.stream = nethernet_byte_stream_for_tcp(tcp);
    } else {
        const nethernet_tls_profile *profile = link_tls_profile(link, server);
        nethernet_tls_stream *tls = NULL;

        if (profile != NULL) {
            status = nethernet_tls_stream_connect(
                link->allocator, loop,
                &(nethernet_tls_server){.profile = profile, .remote = &link->server_address, .name = server->url.host},
                &events, link, &tls);
            link->connection.stream = nethernet_byte_stream_for_tls(tls);
        }
    }

    if (status != NETHERNET_STATUS_OK) {
        link_wait_next_server(link);

        return;
    }

    link->connection.open = true;
    link->connection.connecting = true;
    link_arm(link, nethernet_monotonic_clock_now_ms() + NETHERNET_RELAY_CONNECT_TIMEOUT_MS);
}

static void link_on_lookup(void *context, const nethernet_status status, const nethernet_address *addresses,
                           const size_t count)
{
    nethernet_relay_link *link = context;
    link->lookup = NULL;
    const nethernet_address *chosen =
        status == NETHERNET_STATUS_OK ? nethernet_name_lookup_pick(addresses, count, link->family) : NULL;

    if (chosen == NULL) {
        link_wait_next_server(link);

        return;
    }

    link->server_address = *chosen;

    if (link->servers[link->active].url.transport == NETHERNET_ICE_TRANSPORT_UDP) {
        link_start_client(link);
    } else if (link->servers[link->active].url.transport == NETHERNET_ICE_TRANSPORT_DTLS) {
        link_connect_dtls(link);
    } else {
        link_connect(link);
    }
}

static void link_attempt(nethernet_relay_link *link)
{
    const nethernet_relay_server *server = &link->servers[link->active];

    if (nethernet_name_lookup_start(link->resolver, link->worker, server->url.host, server->url.port, link_on_lookup,
                                    link, &link->lookup) != NETHERNET_STATUS_OK) {
        link->lookup = NULL;
        link_wait_next_server(link);
    }
}

static void link_timer(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_relay_link *link = context;
    const uint64_t now_ms = nethernet_monotonic_clock_now_ms();
    const bool handshaking = link->connection.dtls != NULL && link->connection.connecting;

    if (link->failed || link->connection.dtls_failed ||
        (handshaking && now_ms >= link->connection.connect_deadline_ms)) {
        nethernet_turn_client_destroy(link->client);
        link->client = NULL;
        link->failed = false;
        link_close_stream(link);
        link_close_dtls(link);
        link_wait_next_server(link);
    } else if (handshaking) {
        link_schedule_handshake(link, now_ms);
    } else if (link->connection.connecting) {
        link_close_stream(link);
        link_wait_next_server(link);
    } else if (link->client != NULL) {
        link_schedule_client(link);
    } else if (link->lookup == NULL && !link->stopped) {
        link_attempt(link);
    }
}

void nethernet_relay_link_init(nethernet_relay_link *link, nethernet_worker *worker,
                               const nethernet_allocator *allocator, const nethernet_address_family family,
                               const nethernet_relay_link_callbacks *callbacks)
{
    memset(link, 0, sizeof(*link));
    link->worker = worker;
    link->allocator = allocator;
    link->family = family;
    link->callbacks = *callbacks;
    link->retry_ms = NETHERNET_RELAY_RETRY_MIN_MS;
    nethernet_timer_init(&link->timer, link_timer, link);
}

nethernet_status nethernet_relay_link_add_server(nethernet_relay_link *link, nethernet_name_resolver *resolver,
                                                 const nethernet_relay_server *server)
{
    if (resolver == NULL || link->stopped || nethernet_crypto_library_acquire() != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    for (size_t index = 0; index < link->server_count; ++index) {
        nethernet_relay_server *known = &link->servers[index];

        if (nethernet_ice_server_url_same(&known->url, &server->url)) {
            nethernet_tls_profile_retain(server->tls);
            nethernet_tls_profile_destroy(known->tls);
            nethernet_secure_zero(known->password, sizeof(known->password));
            *known = *server;

            return NETHERNET_STATUS_OK;
        }
    }

    if (link->server_count == NETHERNET_RELAY_SERVER_LIMIT) {
        return NETHERNET_STATUS_LIMIT_REACHED;
    }

    link->resolver = resolver;
    nethernet_tls_profile_retain(server->tls);
    link->servers[link->server_count++] = *server;

    if (link->server_count == 1) {
        link->active = 0;
        link_attempt(link);
    }

    return NETHERNET_STATUS_OK;
}

bool nethernet_relay_link_receive(nethernet_relay_link *link, const nethernet_address *source, const uint8_t *data,
                                  const size_t size)
{
    if (link->connection.dtls != NULL && nethernet_address_same_endpoint(source, &link->server_address)) {
        const uint64_t now_ms = nethernet_monotonic_clock_now_ms();

        if (!link->connection.dtls_failed) {
            nethernet_dtls_transport_receive(link->connection.dtls, data, size, now_ms);
        }

        link_schedule_handshake(link, now_ms);

        return true;
    }

    if (link->client == NULL || link->failed || link->connection.open ||
        !nethernet_address_same_endpoint(source, &link->server_address)) {
        return false;
    }

    (void)nethernet_turn_client_receive(link->client, data, size, nethernet_monotonic_clock_now_ms());
    link_schedule_client(link);

    return true;
}

nethernet_status nethernet_relay_link_send(nethernet_relay_link *link, const nethernet_address *peer,
                                           const uint8_t *data, const size_t size)
{
    if (!link->ready || link->client == NULL) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    const nethernet_status status = nethernet_turn_client_send(link->client, peer, data, size,
                                                               nethernet_monotonic_clock_now_ms());
    link_schedule_client(link);

    return status;
}

const nethernet_address *nethernet_relay_link_relayed(const nethernet_relay_link *link)
{
    return link->ready && link->client != NULL ? nethernet_turn_client_relayed(link->client) : NULL;
}

void nethernet_relay_link_stop(nethernet_relay_link *link)
{
    link->stopped = true;
    nethernet_timer_wheel_cancel(nethernet_worker_timers(link->worker), &link->timer);

    if (link->lookup != NULL) {
        nethernet_name_lookup_cancel(link->lookup);
        link->lookup = NULL;
    }

    if (link->client != NULL) {
        if (!link->failed) {
            nethernet_turn_client_close(link->client, nethernet_monotonic_clock_now_ms());
        }

        nethernet_turn_client_destroy(link->client);
        link->client = NULL;
    }

    if (link->connection.open) {
        link->connection.open = false;
        link->connection.connecting = false;
        nethernet_byte_stream_close_after_flush(link->connection.stream);
    }

    if (link->connection.dtls != NULL) {
        nethernet_dtls_transport_close(link->connection.dtls);
        link_close_dtls(link);
    }

    nethernet_tls_profile_destroy(link->connection.system_dtls);
    link->connection.system_dtls = NULL;

    for (size_t index = 0; index < link->server_count; ++index) {
        nethernet_tls_profile_destroy(link->servers[index].tls);
    }

    nethernet_tls_profile_destroy(link->connection.system_tls);
    link->connection.system_tls = NULL;
    link->ready = false;
    nethernet_secure_zero(link->servers, sizeof(link->servers));
    link->server_count = 0;
}
