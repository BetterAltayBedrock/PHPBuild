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
 * @file xbox_dial.c
 * @brief Xbox dial: offer and candidates through the signaling service, optional service identity, host check.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "nethernet/xbox_dial.h"
#include "api/dial/host_answer.h"
#include "api/dial/xbox_dial_record.h"
#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/random.h"
#include "security/crypto/secure_zero.h"
#include "security/identity/identity_assertion.h"
#include "signaling/xbox/account/xbox_account_record.h"

/* Spreads the sessions of Xbox dials over the workers. */
static nethernet_atomic_u32 xbox_dial_rotation;

static void xbox_dial_stop_signaling(nethernet_xbox_dial_job *job)
{
    nethernet_timer_wheel_cancel(nethernet_worker_timers(job->control_worker), &job->control.timer);
    nethernet_xbox_signaling_close(job->control.signaling);
    job->control.signaling = NULL;
}

static nethernet_status xbox_dial_send(nethernet_xbox_dial_job *job, const nethernet_negotiation_kind kind,
                                       const char *data, const size_t size)
{
    const nethernet_negotiation_signal signal = {
        .kind = kind,
        .connection_id = job->request.connection_id,
        .data = data,
        .data_size = size,
    };

    return nethernet_xbox_signaling_send(job->control.signaling, job->request.server, &signal);
}

static void xbox_dial_send_lines(nethernet_xbox_dial_job *job, const char *text, const size_t size)
{
    for (size_t start = 0; start < size;) {
        const char *line = text + start;
        const char *end = memchr(line, '\n', size - start);
        const size_t length = end != NULL ? (size_t)(end - line) : size - start;
        (void)xbox_dial_send(job, NETHERNET_NEGOTIATION_CANDIDATE_ADD, line, length);
        start += length + 1;
    }
}

void nethernet_xbox_dial_control_note(nethernet_xbox_dial_job *job, const nethernet_xbox_dial_note_kind kind,
                                      const char *data, const size_t size)
{
    const bool negotiating =
        job->control.step == NETHERNET_XBOX_DIAL_WAIT_ANSWER || job->control.step == NETHERNET_XBOX_DIAL_ANSWERED;

    if (job->control.signaling == NULL || !negotiating) {
        return;
    }

    if (kind == NETHERNET_XBOX_DIAL_NOTE_SEND_OFFER && !job->control.offer_sent) {
        if (xbox_dial_send(job, NETHERNET_NEGOTIATION_CONNECT_REQUEST, data, size) != NETHERNET_STATUS_OK) {
            nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);

            return;
        }

        job->control.offer_sent = true;
    } else if (kind == NETHERNET_XBOX_DIAL_NOTE_SEND_CANDIDATES && job->control.offer_sent) {
        /* Candidates learned before the offer left travel in the lines that follow it. */
        xbox_dial_send_lines(job, data, size);
    }
}

static void xbox_dial_on_credentials(void *context, const nethernet_ice_servers *servers)
{
    nethernet_xbox_dial_job *job = context;
    nethernet_xbox_dial_servers found = {0};

    found.url_count = nethernet_ice_servers_binding_urls(servers, found.urls, NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT);
    found.relay_count = nethernet_ice_servers_relays(servers, found.relays, NETHERNET_RELAY_SERVER_LIMIT);

    if (found.url_count > 0 || found.relay_count > 0) {
        (void)nethernet_xbox_dial_note_post(job, job->session_worker, NETHERNET_XBOX_DIAL_NOTE_SERVERS, &found,
                                            sizeof(found));
    }

    nethernet_secure_zero(&found, sizeof(found));
}

/* The identity of the host is checked before its answer reaches the session. */
static void xbox_dial_on_answer(nethernet_xbox_dial_job *job, const nethernet_negotiation_signal *signal)
{
    const nethernet_text_view answer = {.data = signal->data, .size = signal->data_size};
    const nethernet_close_reason outcome =
        nethernet_host_answer_check(job->account->allocator, answer, job->request.config.trust_host,
                                    job->request.server, job->request.config.trust_user);

    if (outcome != NETHERNET_CLOSE_LOCAL) {
        nethernet_xbox_dial_request_fail(job, outcome);

        return;
    }

    if (!nethernet_xbox_dial_note_post(job, job->session_worker, NETHERNET_XBOX_DIAL_NOTE_ANSWER, signal->data,
                                       signal->data_size)) {
        nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);

        return;
    }

    nethernet_timer_wheel *timers = nethernet_worker_timers(job->control_worker);
    job->control.step = NETHERNET_XBOX_DIAL_ANSWERED;
    nethernet_timer_wheel_cancel(timers, &job->control.timer);
    nethernet_timer_wheel_arm(timers, &job->control.timer,
                              nethernet_monotonic_clock_now_ms() + NETHERNET_XBOX_DIAL_CANDIDATE_WINDOW_MS);
}

/* Compares two signaling addresses; the letters of a messaging ID may arrive in either case. */
static bool xbox_dial_same_address(const char *left, const char *right)
{
    size_t index = 0;

    for (; left[index] != '\0' && right[index] != '\0'; ++index) {
        const char first = left[index] >= 'A' && left[index] <= 'Z' ? (char)(left[index] + ('a' - 'A')) : left[index];
        const char second =
            right[index] >= 'A' && right[index] <= 'Z' ? (char)(right[index] + ('a' - 'A')) : right[index];

        if (first != second) {
            return false;
        }
    }

    return left[index] == right[index];
}

static void xbox_dial_on_signal(void *context, const char *from, const char *network_id,
                                const nethernet_negotiation_signal *signal)
{
    nethernet_xbox_dial_job *job = context;
    (void)network_id;

    if (!xbox_dial_same_address(from, job->request.server) || signal->connection_id != job->request.connection_id) {
        return;
    }

    if (signal->kind == NETHERNET_NEGOTIATION_CONNECT_RESPONSE &&
        job->control.step == NETHERNET_XBOX_DIAL_WAIT_ANSWER) {
        xbox_dial_on_answer(job, signal);
    } else if (signal->kind == NETHERNET_NEGOTIATION_CANDIDATE_ADD) {
        (void)nethernet_xbox_dial_note_post(job, job->session_worker, NETHERNET_XBOX_DIAL_NOTE_CANDIDATE, signal->data,
                                            signal->data_size);
    } else if (signal->kind == NETHERNET_NEGOTIATION_CONNECT_ERROR) {
        nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

static void xbox_dial_on_connected(void *context)
{
    nethernet_xbox_dial_job *job = context;

    if (job->control.step != NETHERNET_XBOX_DIAL_WAIT_SIGNALING) {
        return;
    }

    job->control.step = NETHERNET_XBOX_DIAL_WAIT_ANSWER;

    if (!nethernet_xbox_dial_note_post(job, job->session_worker, NETHERNET_XBOX_DIAL_NOTE_DESCRIBE, NULL, 0)) {
        nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

static const nethernet_xbox_signaling_events xbox_dial_signaling_events = {
    .on_connected = xbox_dial_on_connected,
    .on_signal = xbox_dial_on_signal,
    .on_credentials = xbox_dial_on_credentials,
};

static void xbox_dial_open_signaling(nethernet_xbox_dial_job *job)
{
    job->control.step = NETHERNET_XBOX_DIAL_WAIT_SIGNALING;

    if (nethernet_xbox_signaling_open(job->account, job->request.config.signaling, job->request.own,
                                      &xbox_dial_signaling_events, job, &job->control.signaling) !=
        NETHERNET_STATUS_OK) {
        nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

static nethernet_status xbox_dial_build_identity(nethernet_xbox_dial_job *job, const char *token)
{
    nethernet_xbox_account *account = job->account;
    const uint8_t *fingerprint = job->transport.fingerprint;
    char domain[NETHERNET_XBOX_URL_LIMIT + 2];
    const size_t issuer_size = NETHERNET_ARRAY_TEXT_LENGTH(account->auth_issuer);
    (void)snprintf(domain, sizeof(domain), "%s%s", account->auth_issuer,
                   issuer_size > 0 && account->auth_issuer[issuer_size - 1] == '/' ? "" : "/");
    size_t size = 0;
    const nethernet_status status =
        token != NULL
            ? nethernet_identity_create_player(account->allocator, token, &job->control.player_key, fingerprint, domain,
                                               (nethernet_text_output){.buffer = NULL, .capacity = 0, .size = &size})
            : nethernet_identity_create_offline_player(account->allocator, &job->control.player_key, fingerprint,
                                                       time(NULL),
                                                       (nethernet_text_output){.buffer = NULL, .capacity = 0,
                                                                               .size = &size});

    if (status != NETHERNET_STATUS_BUFFER_TOO_SMALL) {
        return status;
    }

    job->control.identity = nethernet_allocate(account->allocator, size + 1, 1);

    if (job->control.identity == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    job->control.identity_size = size;

    return token != NULL
               ? nethernet_identity_create_player(
                     account->allocator, token, &job->control.player_key, fingerprint, domain,
                     (nethernet_text_output){.buffer = job->control.identity, .capacity = size + 1, .size = &size})
               : nethernet_identity_create_offline_player(
                     account->allocator, &job->control.player_key, fingerprint, time(NULL),
                     (nethernet_text_output){.buffer = job->control.identity, .capacity = size + 1, .size = &size});
}

static void xbox_dial_on_token(void *context, const nethernet_status status, const char *token)
{
    nethernet_xbox_dial_job *job = context;
    job->control.token_request = NULL;

    if (status != NETHERNET_STATUS_OK || xbox_dial_build_identity(job, token) != NETHERNET_STATUS_OK) {
        nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);

        return;
    }

    xbox_dial_open_signaling(job);
}

/* The player identity comes first; a service identity needs a token for the player key. */
static void xbox_dial_signed_in(nethernet_xbox_dial_job *job)
{
    if (job->control.watching) {
        nethernet_xbox_account_unwatch(job->account, &job->control.watcher);
        job->control.watching = false;
    }

    nethernet_status status = nethernet_signing_key_generate(&job->control.player_key);

    if (status == NETHERNET_STATUS_OK && job->request.config.service_identity) {
        nethernet_ec_public_point point;
        nethernet_signing_key_public_point(&job->control.player_key, &point);
        job->control.step = NETHERNET_XBOX_DIAL_WAIT_TOKEN;
        status = nethernet_multiplayer_token_request_start(job->account, &point, xbox_dial_on_token, job,
                                                           &job->control.token_request);
    } else if (status == NETHERNET_STATUS_OK) {
        status = xbox_dial_build_identity(job, NULL);

        if (status == NETHERNET_STATUS_OK) {
            xbox_dial_open_signaling(job);
        }
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

static void xbox_dial_on_tokens(void *context)
{
    nethernet_xbox_dial_job *job = context;

    if (job->control.step == NETHERNET_XBOX_DIAL_WAIT_ACCOUNT) {
        xbox_dial_signed_in(job);
    }
}

static void xbox_dial_timer(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_xbox_dial_job *job = context;

    if (job->control.step == NETHERNET_XBOX_DIAL_ANSWERED) {
        xbox_dial_stop_signaling(job);
    } else {
        nethernet_xbox_dial_request_fail(job, NETHERNET_CLOSE_SIGNALING_FAILED);
    }
}

void nethernet_xbox_dial_control_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    nethernet_xbox_dial_job *job = NETHERNET_CONTAINER_OF(task, nethernet_xbox_dial_job, start_task);
    nethernet_xbox_account *account = job->account;
    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &job->control.timer,
                              nethernet_monotonic_clock_now_ms() + job->request.config.signaling_timeout_ms);
    job->control.step = NETHERNET_XBOX_DIAL_WAIT_ACCOUNT;

    if (nethernet_xbox_account_is_ready(account)) {
        xbox_dial_signed_in(job);
    } else {
        job->control.watcher =
            (nethernet_xbox_account_watcher){.next = NULL, .on_tokens = xbox_dial_on_tokens, .context = job};
        nethernet_xbox_account_watch(account, &job->control.watcher);
        job->control.watching = true;
    }
}

void nethernet_xbox_dial_control_finish(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_xbox_dial_job *job = NETHERNET_CONTAINER_OF(task, nethernet_xbox_dial_job, close_task);
    const nethernet_xbox_account *account = job->account;
    job->control.step = NETHERNET_XBOX_DIAL_FINISHED;
    xbox_dial_stop_signaling(job);

    if (job->control.watching) {
        nethernet_xbox_account_unwatch(job->account, &job->control.watcher);
        job->control.watching = false;
    }

    if (job->control.token_request != NULL) {
        nethernet_multiplayer_token_request_cancel(job->control.token_request);
        job->control.token_request = NULL;
    }

    if (job->control.identity != NULL) {
        nethernet_secure_zero(job->control.identity, job->control.identity_size + 1);
        nethernet_release(account->allocator, job->control.identity, job->control.identity_size + 1);
        job->control.identity = NULL;
    }

    nethernet_signing_key_destroy(&job->control.player_key);
    nethernet_xbox_dial_release(job);
}

void nethernet_xbox_dial_config_init(nethernet_xbox_dial_config *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->local_address = (nethernet_address){.family = NETHERNET_ADDRESS_IPV4};
    config->service_identity = true;
    config->signaling_timeout_ms = 30000;
    nethernet_session_limits_init(&config->limits);
}

nethernet_status nethernet_xbox_dial(nethernet_runtime *runtime, const nethernet_xbox_dial_config *config)
{
    if (runtime == NULL || config == NULL || config->account == NULL || config->account->runtime != runtime ||
        config->server_network_id == NULL || config->signaling_timeout_ms == 0 ||
        (config->signaling != NETHERNET_XBOX_SIGNALING_JSON_RPC &&
         config->signaling != NETHERNET_XBOX_SIGNALING_WEBSOCKET)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const size_t server_size = nethernet_bounded_length(config->server_network_id, NETHERNET_SIGNALING_PEER_LIMIT + 1);
    const size_t own_size = config->network_id != NULL ? nethernet_bounded_length(config->network_id,
                                                                                  NETHERNET_SIGNALING_PEER_LIMIT + 1)
                                                       : 0;

    if (server_size == 0 || server_size > NETHERNET_SIGNALING_PEER_LIMIT || own_size > NETHERNET_SIGNALING_PEER_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_xbox_account *account = config->account;
    nethernet_xbox_dial_job *job = nethernet_allocate_zeroed(account->allocator, sizeof(*job),
                                                             _Alignof(nethernet_xbox_dial_job));

    if (job == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    uint64_t random = 0;
    nethernet_status status = nethernet_random_u64(&job->request.connection_id);

    if (status == NETHERNET_STATUS_OK && config->network_id == NULL) {
        status = nethernet_random_u64(&random);
        job->request.own[nethernet_decimal_format_u64(random | 1u, job->request.own, sizeof(job->request.own) - 1)] =
            '\0';
    } else if (status == NETHERNET_STATUS_OK) {
        memcpy(job->request.own, config->network_id, own_size);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_dial_relay_copy(&job->transport.relay, account->allocator, config->turn_servers,
                                           config->turn_server_count, config->relay_only, true);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_dial_relay_clear(&job->transport.relay);
        nethernet_release(account->allocator, job, sizeof(*job));

        return status;
    }

    const uint32_t index =
        nethernet_atomic_u32_fetch_add(&xbox_dial_rotation, 1) % nethernet_runtime_loop_count(runtime);
    nethernet_atomic_u32_store(&job->references, 1);
    job->account = account;
    job->control_worker = account->worker;
    job->session_worker = nethernet_runtime_worker_at(runtime, index);
    job->request.config = *config;
    job->request.config.server_network_id = NULL;
    job->request.config.network_id = NULL;
    job->request.config.turn_servers = NULL;
    memcpy(job->request.server, config->server_network_id, server_size);
    nethernet_timer_init(&job->control.timer, xbox_dial_timer, job);

    nethernet_xbox_account_retain(account);
    job->start_task.run = nethernet_xbox_dial_session_start;
    nethernet_worker_post(job->session_worker, &job->start_task);

    return NETHERNET_STATUS_OK;
}
