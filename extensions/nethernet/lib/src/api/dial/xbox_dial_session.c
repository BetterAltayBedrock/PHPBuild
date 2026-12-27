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
 * @file xbox_dial_session.c
 * @brief Session half of an Xbox dial: port, credentials and session on the worker chosen for them.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "api/dial/xbox_dial_record.h"
#include "api/session/session_control.h"
#include "core/base/container_of.h"
#include "core/log/log_categories.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
#include "platform/runtime/worker.h"
#include "security/crypto/certificate.h"
#include "security/crypto/secure_zero.h"
#include "signaling/xbox/account/xbox_account_record.h"

/* Writes the candidate lines and hands them to the control half. */
static void session_post_candidates(nethernet_xbox_dial_job *job)
{
    const nethernet_allocator *allocator = job->account->allocator;
    size_t size = 0;
    (void)nethernet_session_candidate_lines(job->transport.session, NULL, 0, &size);
    char *text = nethernet_allocate(allocator, size + 1, 1);

    if (text == NULL) {
        return;
    }

    if (nethernet_session_candidate_lines(job->transport.session, text, size + 1, &size) == NETHERNET_STATUS_OK &&
        size > 0) {
        (void)nethernet_xbox_dial_note_post(job, job->control_worker, NETHERNET_XBOX_DIAL_NOTE_SEND_CANDIDATES, text,
                                            size);
    }

    nethernet_release(allocator, text, size + 1);
}

static void session_describe(nethernet_xbox_dial_job *job)
{
    const nethernet_allocator *allocator = job->account->allocator;
    size_t size = 0;
    const nethernet_session_description description = {
        .identity = job->control.identity,
        .trickle = true,
    };
    (void)nethernet_session_describe(job->transport.session, &description, NULL, 0, &size);
    const size_t capacity = size + 1;
    char *text = nethernet_allocate(allocator, capacity, 1);
    const bool sent = text != NULL &&
                      nethernet_session_describe(job->transport.session, &description, text, capacity, &size) ==
                      NETHERNET_STATUS_OK &&
                      nethernet_xbox_dial_note_post(job, job->control_worker, NETHERNET_XBOX_DIAL_NOTE_SEND_OFFER, text,
                                                    size);

    if (text != NULL) {
        nethernet_secure_zero(text, capacity);
        nethernet_release(allocator, text, capacity);
    }

    if (!sent) {
        nethernet_session_fail(job->transport.session, NETHERNET_CLOSE_SIGNALING_FAILED);

        return;
    }

    session_post_candidates(job);
}

static void session_use_servers(const nethernet_xbox_dial_job *job, const nethernet_xbox_dial_servers *servers)
{
    nethernet_name_resolver *resolver = nethernet_runtime_name_resolver(job->account->runtime);

    if (resolver == NULL) {
        return;
    }

    for (size_t index = 0; index < servers->url_count; ++index) {
        (void)nethernet_session_port_add_stun_server(job->transport.port, resolver, &servers->urls[index]);
    }

    for (size_t index = 0; index < servers->relay_count; ++index) {
        (void)nethernet_session_port_add_relay_server(job->transport.port, resolver, &servers->relays[index]);
    }
}

void nethernet_xbox_dial_session_note(nethernet_xbox_dial_job *job, const nethernet_xbox_dial_note_kind kind,
                                      void *data, const size_t size)
{
    if (job->transport.session == NULL) {
        return;
    }

    switch (kind) {
    case NETHERNET_XBOX_DIAL_NOTE_DESCRIBE:
        session_describe(job);

        break;
    case NETHERNET_XBOX_DIAL_NOTE_ANSWER:
        if (nethernet_session_apply_remote(job->transport.session, data, size) != NETHERNET_STATUS_OK) {
            nethernet_session_fail(job->transport.session, NETHERNET_CLOSE_SIGNALING_FAILED);
        }

        break;
    case NETHERNET_XBOX_DIAL_NOTE_CANDIDATE:
        (void)nethernet_session_add_remote_candidate(job->transport.session, data, size);

        break;
    case NETHERNET_XBOX_DIAL_NOTE_SERVERS:
        if (size == sizeof(nethernet_xbox_dial_servers)) {
            session_use_servers(job, data);
        }

        break;
    default:
        break;
    }
}

/* A public or relayed address learned later is trickled; the host ignores duplicates. */
static void session_candidates_changed(void *context)
{
    nethernet_xbox_dial_job *job = context;

    if (job->transport.session == NULL) {
        return;
    }

    (void)nethernet_session_refresh_paths(job->transport.session);
    session_post_candidates(job);
}

/* Lets go of what the session worker owns, then hands the dial to the control half. */
static void session_let_go(nethernet_xbox_dial_job *job)
{
    nethernet_dial_relay_clear(&job->transport.relay);

    if (job->transport.port != NULL) {
        nethernet_session_port_watch_candidates(job->transport.port, NULL, NULL);
    }

    nethernet_session_port_release(job->transport.port);
    nethernet_session_credentials_release(job->transport.credentials);
    job->transport.port = NULL;
    job->transport.credentials = NULL;
    job->close_task.run = nethernet_xbox_dial_control_finish;
    nethernet_worker_post(job->control_worker, &job->close_task);
}

static void session_release(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    session_let_go(NETHERNET_CONTAINER_OF(task, nethernet_xbox_dial_job, close_task));
}

static void session_closed(void *context, nethernet_session *session, const nethernet_close_reason reason)
{
    (void)session;
    (void)reason;
    nethernet_xbox_dial_job *job = context;
    job->transport.session = NULL;
    job->close_task.run = session_release;
    nethernet_worker_post(job->session_worker, &job->close_task);
}

void nethernet_xbox_dial_session_start(nethernet_worker_task *task, nethernet_worker *worker)
{
    nethernet_xbox_dial_job *job = NETHERNET_CONTAINER_OF(task, nethernet_xbox_dial_job, start_task);
    const nethernet_xbox_account *account = job->account;
    nethernet_status status = nethernet_session_credentials_create(account->allocator, &job->transport.credentials);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_session_port_open(worker, account->allocator, &job->request.config.local_address, NULL, 0,
                                             &job->transport.port);
    }

    if (status == NETHERNET_STATUS_OK) {
        nethernet_dial_relay_attach(&job->transport.relay, account->runtime, job->transport.port);
        nethernet_session_port_watch_candidates(job->transport.port, session_candidates_changed, job);
        const nethernet_session_setup setup = {
            .port = job->transport.port,
            .credentials = job->transport.credentials,
            .offerer = true,
            .form = NETHERNET_SIGNALING_XBOX,
            .network_id = job->request.server,
            .limits = &job->request.config.limits,
            .events = &job->request.config.events,
            .observer = {.on_closed = session_closed, .context = job},
            .relay_only = job->transport.relay.relay_only,
        };
        status = nethernet_session_create(&setup, &job->transport.session);
    }

    if (status != NETHERNET_STATUS_OK) {
        NETHERNET_LOG_FIELDS(nethernet_worker_log_category(worker, NETHERNET_LOG_DIAL),
                             NETHERNET_LOG_LEVEL_WARNING, "Xbox dial failed",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status)));

        if (job->request.config.events.on_closed != NULL) {
            job->request.config.events.on_closed(NULL, NETHERNET_CLOSE_SIGNALING_FAILED,
                                                 job->request.config.events.user);
        }

        session_let_go(job);

        return;
    }

    memcpy(job->transport.fingerprint, nethernet_certificate_fingerprint(job->transport.credentials->certificate),
           sizeof(job->transport.fingerprint));

    job->start_task.run = nethernet_xbox_dial_control_start;
    nethernet_worker_post(job->control_worker, &job->start_task);
}
