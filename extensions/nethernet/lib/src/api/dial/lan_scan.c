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
 * @file lan_scan.c
 * @brief LAN scan: broadcasts discovery requests and reports each game that answers once.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/lan.h"
#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/random.h"
#include "signaling/lan/lan_server_data.h"
#include "signaling/lan/lan_signaling.h"

#define LAN_SCAN_SEEN_LIMIT 256u /**< Games remembered to report each once. */

/** @brief Scan in progress on the first worker. */
typedef struct lan_scan_job {
    nethernet_worker_task task;               /**< Start and release; first member. */
    const nethernet_allocator *allocator;     /**< Provider. */
    nethernet_worker *worker;                 /**< Worker of the scan. */
    nethernet_lan_scan_config config;         /**< Settings. */
    nethernet_lan_server_function on_server;  /**< Game receiver. */
    nethernet_lan_scan_done_function on_done; /**< End receiver. */
    void *user;                               /**< Argument of the receivers. */
    nethernet_lan_signaling *signaling;       /**< Socket. */
    nethernet_timer request_timer;            /**< Next request. */
    nethernet_timer end_timer;                /**< End of the scan. */
    nethernet_worker_operation operation;     /**< Ends the scan with the runtime. */
    size_t seen_count;                        /**< Games reported. */
    uint64_t seen[LAN_SCAN_SEEN_LIMIT];       /**< Their network IDs. */
} lan_scan_job;

static void lan_scan_free(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    lan_scan_job *job = NETHERNET_CONTAINER_OF(task, lan_scan_job, task);
    nethernet_release(job->allocator, job, sizeof(*job));
}

static void lan_scan_finish(lan_scan_job *job, const nethernet_status status)
{
    nethernet_timer_wheel *timers = nethernet_worker_timers(job->worker);
    nethernet_worker_untrack(job->worker, &job->operation);
    nethernet_timer_wheel_cancel(timers, &job->request_timer);
    nethernet_timer_wheel_cancel(timers, &job->end_timer);
    nethernet_lan_signaling_close(job->signaling);
    job->signaling = NULL;
    job->on_done(status, job->user);
    job->task.run = lan_scan_free;
    nethernet_worker_post(job->worker, &job->task);
}

static bool lan_scan_first_sight(lan_scan_job *job, const uint64_t network_id)
{
    for (size_t index = 0; index < job->seen_count; ++index) {
        if (job->seen[index] == network_id) {
            return false;
        }
    }

    /* A game that cannot be remembered would be reported with each of its responses. */
    if (job->seen_count == LAN_SCAN_SEEN_LIMIT) {
        return false;
    }

    job->seen[job->seen_count++] = network_id;

    return true;
}

static void lan_scan_on_response(void *context, const uint64_t sender_id, const nethernet_address *source,
                                 const uint8_t *data, const size_t size)
{
    lan_scan_job *job = context;
    nethernet_lan_server_data decoded;

    if (job->signaling == NULL || sender_id == 0 ||
        nethernet_lan_server_data_read(data, size, &decoded) != NETHERNET_STATUS_OK ||
        !lan_scan_first_sight(job, sender_id)) {
        return;
    }

    const nethernet_lan_server server = {
        .network_id = sender_id,
        .address = *source,
        .announcement =
            {
                .name = decoded.name,
                .protocol = decoded.protocol,
                .version = decoded.version,
                .level = decoded.level,
                .players = decoded.players,
                .max_players = decoded.max_players,
                .game_type = decoded.game_type,
            },
        .editor_world = decoded.editor_world,
        .hardcore = decoded.hardcore,
        .accepts_online_auth = decoded.accepts_online_auth,
        .accepts_self_signed_auth = decoded.accepts_self_signed_auth,
    };
    job->on_server(&server, job->user);
}

static void lan_scan_ignore_signal(void *context, const uint64_t sender_id, const nethernet_address *source,
                                   const nethernet_negotiation_signal *signal)
{
    (void)context;
    (void)sender_id;
    (void)source;
    (void)signal;
}

static void lan_scan_request(nethernet_timer *timer, void *context)
{
    const lan_scan_job *job = context;
    (void)nethernet_lan_signaling_request(job->signaling, &job->config.broadcast_address);
    nethernet_timer_wheel_arm(nethernet_worker_timers(job->worker), timer,
                              nethernet_monotonic_clock_now_ms() + job->config.interval_ms);
}

static void lan_scan_end(nethernet_timer *timer, void *context)
{
    (void)timer;
    lan_scan_finish(context, NETHERNET_STATUS_OK);
}

static void lan_scan_abort(nethernet_worker_operation *operation)
{
    lan_scan_finish(NETHERNET_CONTAINER_OF(operation, lan_scan_job, operation), NETHERNET_STATUS_CLOSED);
}

static void lan_scan_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    lan_scan_job *job = NETHERNET_CONTAINER_OF(task, lan_scan_job, task);
    static const nethernet_lan_signaling_events events = {
        .on_signal = lan_scan_ignore_signal,
        .on_response = lan_scan_on_response,
    };
    /* A process that only scans has not prepared the crypto library through a listener or an account. */
    uint64_t network_id = 0;
    nethernet_status status = nethernet_crypto_library_acquire();
    nethernet_timer_init(&job->request_timer, lan_scan_request, job);
    nethernet_timer_init(&job->end_timer, lan_scan_end, job);

    while (status == NETHERNET_STATUS_OK && network_id == 0) {
        status = nethernet_random_u64(&network_id);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_lan_signaling_open(worker, job->allocator, &job->config.local_address, network_id, &events,
                                              job, &job->signaling);
    }

    if (status != NETHERNET_STATUS_OK) {
        lan_scan_finish(job, status);

        return;
    }

    nethernet_worker_track(worker, &job->operation, lan_scan_abort);
    const uint64_t now = nethernet_monotonic_clock_now_ms();
    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &job->end_timer, now + job->config.duration_ms);
    lan_scan_request(&job->request_timer, job);
}

void nethernet_lan_scan_config_init(nethernet_lan_scan_config *config)
{
    if (config == NULL) {
        return;
    }

    *config = (nethernet_lan_scan_config){
        .local_address = {.family = NETHERNET_ADDRESS_IPV4},
        .broadcast_address = {.family = NETHERNET_ADDRESS_IPV4, .port = NETHERNET_LAN_DEFAULT_PORT,
                              .ip = {255, 255, 255, 255}},
        .duration_ms = 3000,
        .interval_ms = 1000,
    };
}

nethernet_status nethernet_lan_scan(nethernet_runtime *runtime, const nethernet_lan_scan_config *config,
                                    const nethernet_lan_server_function on_server,
                                    const nethernet_lan_scan_done_function on_done, void *user)
{
    if (runtime == NULL || config == NULL || on_server == NULL || on_done == NULL || config->duration_ms == 0 ||
        config->interval_ms == 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const nethernet_allocator *allocator = nethernet_runtime_allocator(runtime);
    lan_scan_job *job = nethernet_allocate_zeroed(allocator, sizeof(*job), _Alignof(lan_scan_job));

    if (job == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    *job = (lan_scan_job){
        .task = {.run = lan_scan_start},
        .allocator = allocator,
        .worker = nethernet_runtime_worker_at(runtime, 0),
        .config = *config,
        .on_server = on_server,
        .on_done = on_done,
        .user = user,
    };
    nethernet_worker_post(job->worker, &job->task);

    return NETHERNET_STATUS_OK;
}
