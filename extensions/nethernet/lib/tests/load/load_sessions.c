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
 * @file load_sessions.c
 * @brief Load test: opens many sessions through endpoint signaling, exchanges echoed messages over them and closes
 * them, reporting setup latency, throughput and the memory each session holds on the host.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nethernet/dial.h"
#include "nethernet/listener.h"
#include "core/concurrency/atomic.h"
#include "core/memory/allocation.h"
#include "core/memory/default_allocator.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/event_loop/event_loop.h"

typedef struct load_options {
    uint32_t sessions;
    uint32_t workers;
    uint32_t messages;
    uint32_t size;
    uint32_t concurrency; /* Dials under way at once; the listener serves 16 requests of one address at a time. */
    uint32_t limit_s;
} load_options;

typedef struct load_client {
    nethernet_atomic_pointer session;
    nethernet_atomic_u64 opened_ms;
    uint64_t dialed_ms;
} load_client;

typedef struct load_state {
    load_options options;
    load_client *clients;
    nethernet_event_loop *pause;
    nethernet_atomic_u32 ready;
    nethernet_atomic_u32 listener_closed;
    nethernet_atomic_u32 opened;
    nethernet_atomic_u32 failed;
    nethernet_atomic_u32 client_closed;
    nethernet_atomic_u32 host_opened;
    nethernet_atomic_u32 host_closed;
    nethernet_atomic_u32 refused_sends;
    nethernet_atomic_u64 echoes;
} load_state;

static load_state state;

static void host_message(nethernet_session *session, const nethernet_channel channel, const uint8_t *data,
                         const size_t size, void *user)
{
    (void)user;

    if (nethernet_session_send(session, channel, data, size) != NETHERNET_STATUS_OK) {
        nethernet_atomic_u32_fetch_add(&state.refused_sends, 1);
    }
}

static void host_open(nethernet_session *session, void *user)
{
    (void)session;
    (void)user;
    nethernet_atomic_u32_fetch_add(&state.host_opened, 1);
}

static void host_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    (void)session;
    (void)reason;
    (void)user;
    nethernet_atomic_u32_fetch_add(&state.host_closed, 1);
}

static bool on_join(nethernet_listener *listener, const nethernet_join_request *request,
                    nethernet_session_events *out_events, void *user)
{
    (void)listener;
    (void)request;
    (void)user;
    *out_events = (nethernet_session_events){
        .on_open = host_open,
        .on_message = host_message,
        .on_writable = NULL,
        .on_closed = host_closed,
        .user = NULL,
    };

    return true;
}

static void on_ready(nethernet_listener *listener, const nethernet_status status, void *user)
{
    (void)listener;
    (void)user;
    nethernet_atomic_u32_store(&state.ready, status == NETHERNET_STATUS_OK ? 1u : 2u);
}

static void on_listener_closed(nethernet_listener *listener, void *user)
{
    (void)listener;
    (void)user;
    nethernet_atomic_u32_store(&state.listener_closed, 1);
}

static void client_open(nethernet_session *session, void *user)
{
    load_client *client = user;
    nethernet_session_retain(session);
    nethernet_atomic_pointer_store(&client->session, session);
    nethernet_atomic_u64_store(&client->opened_ms, nethernet_monotonic_clock_now_ms());
    nethernet_atomic_u32_fetch_add(&state.opened, 1);
}

static void client_message(nethernet_session *session, const nethernet_channel channel, const uint8_t *data,
                           const size_t size, void *user)
{
    (void)session;
    (void)channel;
    (void)data;
    (void)size;
    (void)user;
    nethernet_atomic_u64_fetch_add(&state.echoes, 1);
}

static void client_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    (void)session;
    (void)reason;
    const load_client *client = user;

    if (nethernet_atomic_pointer_load(&client->session) == NULL) {
        nethernet_atomic_u32_fetch_add(&state.failed, 1);
    }

    nethernet_atomic_u32_fetch_add(&state.client_closed, 1);
}

static void pause_ms(const uint32_t duration_ms)
{
    nethernet_event_loop_prepare_wait(state.pause);
    (void)nethernet_event_loop_wait(state.pause, duration_ms);
}

static bool wait_until_u32(const nethernet_atomic_u32 *value, const uint32_t target, const uint32_t limit_s)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + ((uint64_t)limit_s * 1000u);

    while (nethernet_atomic_u32_load(value) < target && nethernet_monotonic_clock_now_ms() < deadline) {
        pause_ms(2);
    }

    return nethernet_atomic_u32_load(value) >= target;
}

static uint64_t memory_in_use(nethernet_runtime *runtime)
{
    nethernet_runtime_metrics metrics;
    nethernet_runtime_read_metrics(runtime, &metrics);

    return metrics.memory_in_use_bytes;
}

static bool parse_options(const int argc, char **argv, load_options *out)
{
    *out =
        (load_options){.sessions = 500, .workers = 2, .messages = 100, .size = 512, .concurrency = 16, .limit_s = 120};

    for (int index = 1; index + 1 < argc; index += 2) {
        const unsigned long value = strtoul(argv[index + 1], NULL, 10);
        const struct {
            const char *name;
            uint32_t *field;
        } options[] = {
            {.name = "--sessions", .field = &out->sessions},       {.name = "--workers", .field = &out->workers},
            {.name = "--messages", .field = &out->messages},       {.name = "--size", .field = &out->size},
            {.name = "--concurrency", .field = &out->concurrency}, {.name = "--limit", .field = &out->limit_s},
        };
        uint32_t *field = NULL;

        for (size_t option = 0; option < sizeof(options) / sizeof(options[0]); ++option) {
            if (strcmp(argv[index], options[option].name) == 0) {
                field = options[option].field;
            }
        }

        if (field == NULL || value == 0 || value > 1000000ul) {
            return false;
        }

        *field = (uint32_t)value;
    }

    return argc % 2 == 1 && out->size <= 65536u;
}

static nethernet_runtime *start_runtime(const uint32_t workers)
{
    nethernet_runtime *runtime = NULL;
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.worker_count = workers;

    return nethernet_runtime_create(&config, &runtime) == NETHERNET_STATUS_OK ? runtime : NULL;
}

static nethernet_listener *start_listener(nethernet_runtime *runtime, const uint8_t *identity_key)
{
    nethernet_listener *listener = NULL;
    nethernet_listener_config config;
    nethernet_listener_config_init(&config);
    config.session_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.endpoint_address =
        (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    config.identity_key = identity_key;
    config.download_service_keys = false;
    config.max_sessions = state.options.sessions;
    /* Every player of the test comes from this address at once. */
    config.offer_rate_per_address = 0;
    config.offer_rate_total = 0;
    config.announcement = (nethernet_announcement){
        .name = "Load",
        .protocol = 924,
        .version = "1.26.60",
        .level = "Load",
        .players = 0,
        .max_players = 0,
        .game_type = 0,
    };
    const nethernet_listener_events events = {
        .on_ready = on_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };

    if (nethernet_listener_create(runtime, &config, &events, &listener) != NETHERNET_STATUS_OK ||
        !wait_until_u32(&state.ready, 1, 10) || nethernet_atomic_u32_load(&state.ready) != 1) {
        return NULL;
    }

    return listener;
}

static void dial_all(nethernet_runtime *client_runtime, const nethernet_address endpoint)
{
    for (uint32_t index = 0; index < state.options.sessions; ++index) {
        while (index - nethernet_atomic_u32_load(&state.opened) - nethernet_atomic_u32_load(&state.failed) >=
               state.options.concurrency) {
            pause_ms(1);
        }

        load_client *client = &state.clients[index];
        nethernet_endpoint_dial_config config;
        nethernet_endpoint_dial_config_init(&config);
        config.server_address = endpoint;
        config.host = "localhost";
        config.local_address =
            (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
        config.events = (nethernet_session_events){
            .on_open = client_open,
            .on_message = client_message,
            .on_writable = NULL,
            .on_closed = client_closed,
            .user = client,
        };
        client->dialed_ms = nethernet_monotonic_clock_now_ms();

        if (nethernet_endpoint_dial(client_runtime, &config) != NETHERNET_STATUS_OK) {
            nethernet_atomic_u32_fetch_add(&state.failed, 1);
        }
    }
}

static int compare_u64(const void *left, const void *right)
{
    const uint64_t a = *(const uint64_t *)left;
    const uint64_t b = *(const uint64_t *)right;

    if (a < b) {
        return -1;
    }

    return a > b ? 1 : 0;
}

static void report_latency(void)
{
    uint64_t *latencies = nethernet_allocate(nethernet_default_allocator(), state.options.sessions * sizeof(uint64_t),
                                             _Alignof(uint64_t));
    size_t count = 0;

    for (uint32_t index = 0; latencies != NULL && index < state.options.sessions; ++index) {
        const uint64_t opened = nethernet_atomic_u64_load(&state.clients[index].opened_ms);

        if (opened != 0) {
            latencies[count++] = opened - state.clients[index].dialed_ms;
        }
    }

    if (count > 0) {
        qsort(latencies, count, sizeof(uint64_t), compare_u64);
        printf("setup latency ms: p50 %llu, p90 %llu, p99 %llu, max %llu\n", (unsigned long long)latencies[count / 2],
               (unsigned long long)latencies[count * 9 / 10], (unsigned long long)latencies[count * 99 / 100],
               (unsigned long long)latencies[count - 1]);
    }

    if (latencies != NULL) {
        nethernet_release(nethernet_default_allocator(), latencies, state.options.sessions * sizeof(uint64_t));
    }
}

static bool exchange(void)
{
    uint8_t *payload = nethernet_allocate(nethernet_default_allocator(), state.options.size, 1);
    const uint64_t opened = nethernet_atomic_u32_load(&state.opened);
    const uint64_t expected = opened * state.options.messages;

    if (payload == NULL) {
        return false;
    }

    memset(payload, 0x5a, state.options.size);
    const uint64_t started = nethernet_monotonic_clock_now_ms();

    for (uint32_t round = 0; round < state.options.messages; ++round) {
        for (uint32_t index = 0; index < state.options.sessions; ++index) {
            nethernet_session *session = nethernet_atomic_pointer_load(&state.clients[index].session);

            if (session != NULL &&
                nethernet_session_send(session, NETHERNET_CHANNEL_RELIABLE, payload, state.options.size) !=
                NETHERNET_STATUS_OK) {
                nethernet_atomic_u32_fetch_add(&state.refused_sends, 1);
            }
        }
    }

    const uint64_t deadline = started + ((uint64_t)state.options.limit_s * 1000u);

    while (nethernet_atomic_u64_load(&state.echoes) < expected && nethernet_monotonic_clock_now_ms() < deadline) {
        pause_ms(2);
    }

    const uint64_t elapsed = nethernet_monotonic_clock_now_ms() - started;
    const uint64_t echoes = nethernet_atomic_u64_load(&state.echoes);
    const double seconds = elapsed > 0 ? (double)elapsed / 1000.0 : 0.001;
    printf("exchange: %llu of %llu echoes in %llu ms, %.0f round trips/s, %.2f MiB/s each way\n",
           (unsigned long long)echoes, (unsigned long long)expected, (unsigned long long)elapsed,
           (double)echoes / seconds, (double)echoes * state.options.size / seconds / 1048576.0);
    nethernet_release(nethernet_default_allocator(), payload, state.options.size);

    return echoes == expected;
}

static void close_all(void)
{
    for (uint32_t index = 0; index < state.options.sessions; ++index) {
        nethernet_session *session = nethernet_atomic_pointer_load(&state.clients[index].session);

        if (session != NULL) {
            nethernet_session_close(session);
        }
    }
}

static void release_all(void)
{
    for (uint32_t index = 0; index < state.options.sessions; ++index) {
        nethernet_session_release(nethernet_atomic_pointer_load(&state.clients[index].session));
    }
}

static int run(nethernet_runtime *server, nethernet_runtime *client, nethernet_listener *listener)
{
    const load_options *options = &state.options;
    const uint64_t baseline = memory_in_use(server);
    const uint64_t started = nethernet_monotonic_clock_now_ms();
    dial_all(client, nethernet_listener_endpoint_address(listener));
    const uint64_t deadline = started + ((uint64_t)options->limit_s * 1000u);

    while (nethernet_atomic_u32_load(&state.opened) + nethernet_atomic_u32_load(&state.failed) < options->sessions &&
           nethernet_monotonic_clock_now_ms() < deadline) {
        pause_ms(2);
    }

    const uint32_t opened = nethernet_atomic_u32_load(&state.opened);
    (void)wait_until_u32(&state.host_opened, opened, 5);
    const uint64_t established = nethernet_monotonic_clock_now_ms() - started;
    const uint64_t in_use = memory_in_use(server);
    printf("sessions: %u opened, %u failed of %u in %llu ms (%.0f sessions/s)\n", opened,
           nethernet_atomic_u32_load(&state.failed), options->sessions, (unsigned long long)established,
           established > 0 ? opened * 1000.0 / (double)established : 0.0);
    report_latency();
    printf("host memory: %.1f KiB per open session (%.2f MiB for all)\n",
           opened > 0 ? (double)(in_use - baseline) / opened / 1024.0 : 0.0, (double)(in_use - baseline) / 1048576.0);
    const bool exchanged = exchange();
    close_all();
    const bool closed = wait_until_u32(&state.host_closed, nethernet_atomic_u32_load(&state.host_opened), 30) &&
                        wait_until_u32(&state.client_closed, options->sessions, 30);
    pause_ms(200);
    const uint64_t after = memory_in_use(server);
    printf("host memory after close: %lld bytes above the baseline\n", (long long)after - (long long)baseline);
    printf("refused sends: %u\n", nethernet_atomic_u32_load(&state.refused_sends));
    const bool success = opened == options->sessions && exchanged && closed && after <= baseline + 65536u &&
                         nethernet_atomic_u32_load(&state.refused_sends) == 0;
    printf("%s\n", success ? "PASS" : "FAIL");

    return success ? 0 : 1;
}

int main(const int argc, char **argv)
{
    uint8_t identity_key[NETHERNET_IDENTITY_KEY_SIZE];

    if (!parse_options(argc, argv, &state.options)) {
        fprintf(stderr,
                "usage: %s [--sessions N] [--workers N] [--messages N] [--size BYTES] "
                "[--concurrency N] [--limit SECONDS]\n",
                argv[0]);

        return 2;
    }

    const size_t clients_size = state.options.sessions * sizeof(load_client);
    state.clients = nethernet_allocate_zeroed(nethernet_default_allocator(), clients_size, _Alignof(load_client));
    nethernet_runtime *server = start_runtime(state.options.workers);
    nethernet_runtime *client = start_runtime(state.options.workers);
    nethernet_listener *listener = NULL;
    int result = 1;

    if (state.clients != NULL && server != NULL && client != NULL &&
        nethernet_event_loop_create(nethernet_default_allocator(), &state.pause) == NETHERNET_STATUS_OK &&
        nethernet_identity_key_generate(identity_key) == NETHERNET_STATUS_OK) {
        listener = start_listener(server, identity_key);
    }

    printf("load: %u sessions, %u workers per side, %u messages of %u bytes, %u dials in flight\n",
           state.options.sessions, state.options.workers, state.options.messages, state.options.size,
           state.options.concurrency);

    if (listener != NULL) {
        result = run(server, client, listener);
        nethernet_listener_close(listener);
        (void)wait_until_u32(&state.listener_closed, 1, 10);
        release_all();
    }

    nethernet_runtime_destroy(client);
    nethernet_runtime_destroy(server);
    nethernet_event_loop_destroy(state.pause);

    if (state.clients != NULL) {
        nethernet_release(nethernet_default_allocator(), state.clients, clients_size);
    }

    return result;
}
