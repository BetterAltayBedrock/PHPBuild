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
 * @file lan_dial.c
 * @brief LAN dial: offer by CONNECTREQUEST, answer and candidates by datagram, host identity checked when present.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/lan.h"
#include "api/dial/dial_relay.h"
#include "api/dial/host_answer.h"
#include "api/dial/player_identity.h"
#include "api/session/session_control.h"
#include "core/base/container_of.h"
#include "core/concurrency/atomic.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/random.h"
#include "security/crypto/secure_zero.h"
#include "security/crypto/text_copy.h"
#include "security/identity/identity_assertion.h"
#include "signaling/lan/lan_signaling.h"

#define LAN_DIAL_TEXT_LIMIT          16384u /**< Longest token and domain accepted. */
#define LAN_DIAL_CANDIDATE_WINDOW_MS 30000u /**< Time host candidates are accepted after the answer. */

/** @brief Identity a LAN dial shows to the host. */
typedef struct lan_dial_identity {
    char *token;                              /**< Copy of the token, or null. */
    char *domain;                             /**< Copy of the domain, or null. */
    uint8_t key[NETHERNET_IDENTITY_KEY_SIZE]; /**< Copy of the key. */
    bool has_key;                             /**< The application gave a key. */
} lan_dial_identity;

/** @brief LAN dial; lives until its session closed. */
typedef struct lan_dial_job {
    nethernet_worker_task task;                 /**< Start and release; first member. */
    const nethernet_allocator *allocator;       /**< Provider. */
    nethernet_worker *worker;                   /**< Worker of the session. */
    nethernet_runtime *runtime;                 /**< Runtime of the dial. */
    nethernet_dial_relay relay;                 /**< TURN settings. */
    bool offered;                               /**< The offer left; later candidates are trickled. */
    nethernet_lan_dial_config config;           /**< Settings with pointers into this job. */
    nethernet_session_credentials *credentials; /**< DTLS credentials. */
    nethernet_session_port *port;               /**< UDP port of the session. */
    nethernet_session *session;                 /**< Session, until it closed. */
    nethernet_lan_signaling *signaling;         /**< Negotiation socket, until the window ends. */
    nethernet_timer timer;                      /**< Answer deadline, then end of the candidate window. */
    uint64_t connection_id;                     /**< Connection ID of the offer. */
    bool answered;                              /**< The answer was applied. */
    lan_dial_identity identity;                 /**< Identity shown to the host. */
} lan_dial_job;

static nethernet_atomic_u32 lan_dial_rotation;

static void lan_dial_stop_signaling(lan_dial_job *job)
{
    nethernet_timer_wheel_cancel(nethernet_worker_timers(job->worker), &job->timer);
    nethernet_lan_signaling_close(job->signaling);
    job->signaling = NULL;
}

static void lan_dial_free(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    lan_dial_job *job = NETHERNET_CONTAINER_OF(task, lan_dial_job, task);
    const nethernet_allocator *allocator = job->allocator;
    lan_dial_stop_signaling(job);
    nethernet_dial_relay_clear(&job->relay);

    if (job->port != NULL) {
        nethernet_session_port_watch_candidates(job->port, NULL, NULL);
    }

    nethernet_session_port_release(job->port);
    nethernet_session_credentials_release(job->credentials);
    nethernet_text_release(allocator, job->identity.token);
    nethernet_text_release(allocator, job->identity.domain);
    nethernet_secure_zero(job->identity.key, sizeof(job->identity.key));
    nethernet_release(allocator, job, sizeof(*job));
}

/* The job goes away after the dispatch in which its session closed. */
static void lan_dial_session_closed(void *context, nethernet_session *session, const nethernet_close_reason reason)
{
    (void)session;
    (void)reason;
    lan_dial_job *job = context;
    job->session = NULL;
    job->task.run = lan_dial_free;
    nethernet_worker_post(job->worker, &job->task);
}

static void lan_dial_fail(lan_dial_job *job, const nethernet_close_reason reason)
{
    if (job->session != NULL) {
        nethernet_session_fail(job->session, reason);
    }
}

static nethernet_status lan_dial_send(lan_dial_job *job, const nethernet_negotiation_kind kind, const char *data,
                                      const size_t size)
{
    const nethernet_negotiation_signal signal = {
        .kind = kind,
        .connection_id = job->connection_id,
        .data = data,
        .data_size = size,
    };

    return nethernet_lan_signaling_send(job->signaling, job->config.server_network_id, &job->config.server_address,
                                        &signal);
}

static nethernet_close_reason lan_dial_check_answer(const lan_dial_job *job, const nethernet_negotiation_signal *signal)
{
    const nethernet_text_view answer = {.data = signal->data, .size = signal->data_size};
    const nethernet_close_reason outcome =
        nethernet_host_answer_check(job->allocator, answer, job->config.trust_host, "", job->config.trust_user);

    if (outcome != NETHERNET_CLOSE_LOCAL) {
        return outcome;
    }

    return nethernet_session_apply_remote(job->session, signal->data, signal->data_size) == NETHERNET_STATUS_OK
               ? NETHERNET_CLOSE_LOCAL
               : NETHERNET_CLOSE_SIGNALING_FAILED;
}

static void lan_dial_on_signal(void *context, const uint64_t sender_id, const nethernet_address *source,
                               const nethernet_negotiation_signal *signal)
{
    (void)source;
    lan_dial_job *job = context;

    if (job->session == NULL || sender_id != job->config.server_network_id ||
        signal->connection_id != job->connection_id) {
        return;
    }

    if (signal->kind == NETHERNET_NEGOTIATION_CONNECT_RESPONSE && !job->answered) {
        const nethernet_close_reason outcome = lan_dial_check_answer(job, signal);

        if (outcome != NETHERNET_CLOSE_LOCAL) {
            lan_dial_fail(job, outcome);

            return;
        }

        job->answered = true;
        nethernet_timer_wheel_cancel(nethernet_worker_timers(job->worker), &job->timer);
        nethernet_timer_wheel_arm(nethernet_worker_timers(job->worker), &job->timer,
                                  nethernet_monotonic_clock_now_ms() + LAN_DIAL_CANDIDATE_WINDOW_MS);
    } else if (signal->kind == NETHERNET_NEGOTIATION_CANDIDATE_ADD) {
        (void)nethernet_session_add_remote_candidate(job->session, signal->data, signal->data_size);
    } else if (signal->kind == NETHERNET_NEGOTIATION_CONNECT_ERROR) {
        lan_dial_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

static void lan_dial_timer(nethernet_timer *timer, void *context)
{
    (void)timer;
    lan_dial_job *job = context;

    if (job->answered) {
        lan_dial_stop_signaling(job);
    } else {
        lan_dial_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

static void lan_dial_send_lines(lan_dial_job *job, const char *text, const size_t size)
{
    for (size_t start = 0; start < size;) {
        const char *line = text + start;
        const char *end = memchr(line, '\n', size - start);
        const size_t length = end != NULL ? (size_t)(end - line) : size - start;
        (void)lan_dial_send(job, NETHERNET_NEGOTIATION_CANDIDATE_ADD, line, length);
        start += length + 1;
    }
}

/* Sends the offer without candidates, then each candidate as its own signal, as the game does. */
static nethernet_status lan_dial_send_offer(lan_dial_job *job)
{
    char *identity = NULL;
    size_t identity_size = 0;
    size_t size = 0;
    char *text = NULL;
    size_t capacity = 0;
    nethernet_status status = nethernet_player_identity_build(
        job->allocator, job->identity.token, job->identity.has_key ? job->identity.key : NULL, job->identity.domain,
        nethernet_certificate_fingerprint(job->credentials->certificate), &identity, &identity_size);

    const nethernet_session_description description = {
        .identity = identity,
        .trickle = true,
    };

    if (status == NETHERNET_STATUS_OK) {
        (void)nethernet_session_describe(job->session, &description, NULL, 0, &size);
        (void)nethernet_session_candidate_lines(job->session, NULL, 0, &capacity);
        capacity = (size > capacity ? size : capacity) + 1;
        text = nethernet_allocate(job->allocator, capacity, 1);
        status = text == NULL ? NETHERNET_STATUS_OUT_OF_MEMORY
                              : nethernet_session_describe(job->session, &description, text, capacity, &size);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = lan_dial_send(job, NETHERNET_NEGOTIATION_CONNECT_REQUEST, text, size);
    }

    if (status == NETHERNET_STATUS_OK &&
        nethernet_session_candidate_lines(job->session, text, capacity, &size) == NETHERNET_STATUS_OK) {
        lan_dial_send_lines(job, text, size);
    }

    if (text != NULL) {
        nethernet_release(job->allocator, text, capacity);
    }

    nethernet_player_identity_release(job->allocator, identity, identity_size);
    job->offered = status == NETHERNET_STATUS_OK;

    return status;
}

/* A relayed candidate that appears after the offer joins the checks and is trickled with the others. */
static void lan_dial_candidates_changed(void *context)
{
    lan_dial_job *job = context;
    size_t size = 0;

    if (job->session == NULL || job->signaling == NULL || !job->offered) {
        return;
    }

    (void)nethernet_session_refresh_paths(job->session);
    (void)nethernet_session_candidate_lines(job->session, NULL, 0, &size);
    char *text = nethernet_allocate(job->allocator, size + 1, 1);

    if (text == NULL) {
        return;
    }

    if (nethernet_session_candidate_lines(job->session, text, size + 1, &size) == NETHERNET_STATUS_OK) {
        lan_dial_send_lines(job, text, size);
    }

    nethernet_release(job->allocator, text, size + 1);
}

static void lan_dial_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    lan_dial_job *job = NETHERNET_CONTAINER_OF(task, lan_dial_job, task);
    char network_id[24];
    network_id[nethernet_decimal_format_u64(job->config.server_network_id, network_id, sizeof(network_id) - 1)] = '\0';
    static const nethernet_lan_signaling_events events = {.on_signal = lan_dial_on_signal, .on_response = NULL};
    nethernet_timer_init(&job->timer, lan_dial_timer, job);
    nethernet_status status = nethernet_session_credentials_create(job->allocator, &job->credentials);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_session_port_open(worker, job->allocator, &job->config.local_address, NULL, 0, &job->port);
    }

    if (status == NETHERNET_STATUS_OK) {
        nethernet_dial_relay_attach(&job->relay, job->runtime, job->port);
        nethernet_session_port_watch_candidates(job->port, lan_dial_candidates_changed, job);
        status = nethernet_lan_signaling_open(worker, job->allocator, &job->config.signaling_address,
                                              job->config.network_id, &events, job, &job->signaling);
    }

    if (status == NETHERNET_STATUS_OK) {
        const nethernet_session_setup setup = {
            .port = job->port,
            .credentials = job->credentials,
            .offerer = true,
            .form = NETHERNET_SIGNALING_LAN,
            .network_id = network_id,
            .limits = &job->config.limits,
            .events = &job->config.events,
            .observer = {.on_closed = lan_dial_session_closed, .context = job},
            .relay_only = job->relay.relay_only,
        };
        status = nethernet_session_create(&setup, &job->session);
    }

    if (status != NETHERNET_STATUS_OK) {
        NETHERNET_LOG_FIELDS(nethernet_worker_log_category(worker, NETHERNET_LOG_DIAL),
                             NETHERNET_LOG_LEVEL_WARNING, "LAN dial failed",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status)));

        if (job->config.events.on_closed != NULL) {
            job->config.events.on_closed(NULL, NETHERNET_CLOSE_SIGNALING_FAILED, job->config.events.user);
        }

        lan_dial_free(&job->task, worker);

        return;
    }

    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &job->timer,
                              nethernet_monotonic_clock_now_ms() + job->config.signaling_timeout_ms);

    if (job->session != NULL && lan_dial_send_offer(job) != NETHERNET_STATUS_OK) {
        lan_dial_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

void nethernet_lan_dial_config_init(nethernet_lan_dial_config *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->signaling_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4};
    config->local_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4};
    config->player_domain = NETHERNET_IDENTITY_OFFLINE_DOMAIN;
    config->signaling_timeout_ms = 10000;
    nethernet_session_limits_init(&config->limits);
}

static bool lan_dial_config_valid(const nethernet_lan_dial_config *config)
{
    const bool token = config->player_token == NULL || (config->player_key != NULL && config->player_domain != NULL);

    return token && config->server_network_id != 0 && config->signaling_timeout_ms > 0 &&
           (config->server_address.family == NETHERNET_ADDRESS_IPV4 ||
            config->server_address.family == NETHERNET_ADDRESS_IPV6);
}

/* Copies the strings of the settings; the job keeps what was copied when a later one fails. */
static nethernet_status lan_dial_copy_texts(lan_dial_job *job, const nethernet_lan_dial_config *config)
{
    nethernet_status status =
        nethernet_text_duplicate(job->allocator, config->player_token, LAN_DIAL_TEXT_LIMIT, &job->identity.token);

    if (status == NETHERNET_STATUS_OK && config->player_token != NULL) {
        status =
            nethernet_text_duplicate(job->allocator, config->player_domain, LAN_DIAL_TEXT_LIMIT, &job->identity.domain);
    }

    return status;
}

nethernet_status nethernet_lan_dial(nethernet_runtime *runtime, const nethernet_lan_dial_config *config)
{
    if (runtime == NULL || config == NULL || !lan_dial_config_valid(config)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const nethernet_allocator *allocator = nethernet_runtime_allocator(runtime);
    lan_dial_job *job = nethernet_allocate_zeroed(allocator, sizeof(*job), _Alignof(lan_dial_job));

    if (job == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    job->allocator = allocator;
    job->runtime = runtime;
    job->config = *config;
    job->config.turn_servers = NULL;
    job->config.player_token = NULL;
    job->config.player_key = NULL;
    job->config.player_domain = NULL;
    nethernet_status status = lan_dial_copy_texts(job, config);

    /* A process that only dials has not prepared the crypto library through a listener or an account. */
    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_crypto_library_acquire();
    }

    while (status == NETHERNET_STATUS_OK && job->config.network_id == 0) {
        status = nethernet_random_u64(&job->config.network_id);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_random_u64(&job->connection_id);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_dial_relay_copy(&job->relay, job->allocator, config->turn_servers, config->turn_server_count,
                                           config->relay_only, false);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_text_release(allocator, job->identity.token);
        nethernet_text_release(allocator, job->identity.domain);
        nethernet_release(allocator, job, sizeof(*job));

        return status;
    }

    if (config->player_key != NULL) {
        memcpy(job->identity.key, config->player_key, NETHERNET_IDENTITY_KEY_SIZE);
        job->identity.has_key = true;
    }

    const uint32_t index =
        nethernet_atomic_u32_fetch_add(&lan_dial_rotation, 1) % nethernet_runtime_loop_count(runtime);
    job->worker = nethernet_runtime_worker_at(runtime, index);

    job->task.run = lan_dial_start;
    nethernet_worker_post(job->worker, &job->task);

    return NETHERNET_STATUS_OK;
}
