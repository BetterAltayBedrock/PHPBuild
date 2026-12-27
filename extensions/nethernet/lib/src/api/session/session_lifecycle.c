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
 * @file session_lifecycle.c
 * @brief Session lifecycle on its worker: creation, connection callbacks, timer, tasks and destruction.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/address.h"
#include "nethernet/close_reason.h"
#include "api/session/session_record.h"
#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/text_builder.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/runtime/worker.h"
#include "transport/sdp/sdp_candidate.h"

uint64_t nethernet_session_now(void)
{
    return nethernet_monotonic_clock_now_ms();
}

static void *session_user(const nethernet_session *session)
{
    return nethernet_atomic_pointer_load(&session->user);
}

void nethernet_session_after_activity(nethernet_session *session)
{
    nethernet_connection_metrics metrics;
    nethernet_connection_read_metrics(session->connection, &metrics);
    nethernet_atomic_u64_store(&session->buffered_bytes, metrics.send_queue_bytes);
    nethernet_timer_wheel *timers = nethernet_worker_timers(session->worker);

    if (nethernet_connection_phase(session->connection) == NETHERNET_CONNECTION_CLOSED) {
        nethernet_timer_wheel_cancel(timers, &session->timer);

        return;
    }

    const uint64_t pending = metrics.send_queue_bytes + nethernet_atomic_u64_load(&session->queued_bytes);

    if (pending <= session->limits.send_queue_limit_bytes / 2 &&
        nethernet_atomic_u32_exchange(&session->wants_writable, 0) != 0 && session->events.on_writable != NULL) {
        session->events.on_writable(session, session_user(session));
    }

    const uint64_t next = nethernet_connection_poll(session->connection, nethernet_session_now());

    if (next == UINT64_MAX) {
        nethernet_timer_wheel_cancel(timers, &session->timer);
    } else {
        nethernet_timer_wheel_arm(timers, &session->timer, next);
    }
}

static void session_destroy(nethernet_session *session)
{
    nethernet_worker_untrack(session->worker, &session->operation);
    nethernet_timer_wheel_cancel(nethernet_worker_timers(session->worker), &session->timer);

    if (session->attached) {
        nethernet_session_port_detach(session->port, &session->endpoint);
    }

    nethernet_connection_destroy(session->connection);
    nethernet_session_port_release(session->port);
    nethernet_session_credentials_release(session->credentials);
    nethernet_release(session->allocator, session, sizeof(*session));
}

static void session_destroy_task(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    session_destroy(NETHERNET_CONTAINER_OF(task, nethernet_session, destroy_task));
}

void nethernet_session_retain(nethernet_session *session)
{
    nethernet_atomic_u32_fetch_add(&session->references, 1);
}

void nethernet_session_release(nethernet_session *session)
{
    if (session == NULL || nethernet_atomic_u32_fetch_sub(&session->references, 1) != 1) {
        return;
    }

    if (nethernet_worker_is_current(session->worker)) {
        session_destroy(session);
    } else {
        session->destroy_task.run = session_destroy_task;
        nethernet_worker_post(session->worker, &session->destroy_task);
    }
}

static void session_finish_task(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_session *session = NETHERNET_CONTAINER_OF(task, nethernet_session, finish_task);
    nethernet_timer_wheel_cancel(nethernet_worker_timers(session->worker), &session->timer);

    if (session->attached) {
        nethernet_session_port_detach(session->port, &session->endpoint);
        session->attached = false;
    }

    nethernet_session_release(session);
}

static void session_send_datagram(void *context, const nethernet_ice_path path, const nethernet_address *destination,
                                  const uint8_t *data, const size_t size)
{
    nethernet_session *session = context;

    if (session->attached) {
        (void)nethernet_session_port_send(session->port, &session->endpoint, path, destination, data, size);
    }
}

static void session_on_open(void *context)
{
    nethernet_session *session = context;
    session->remote = *nethernet_connection_remote_address(session->connection);
    nethernet_atomic_u64_store(&session->reliable_limit,
                               nethernet_connection_message_limit(session->connection, NETHERNET_CHANNEL_RELIABLE));
    nethernet_atomic_u64_store(&session->unreliable_limit,
                               nethernet_connection_message_limit(session->connection, NETHERNET_CHANNEL_UNRELIABLE));
    nethernet_atomic_u32_store(&session->open, 1);

    char peer[NETHERNET_ADDRESS_TEXT_CAPACITY];

    (void)nethernet_address_format(&session->remote, peer, sizeof(peer));
    NETHERNET_LOG_FIELDS(nethernet_worker_log_category(session->worker, NETHERNET_LOG_SESSION),
                         NETHERNET_LOG_LEVEL_INFO, "session opened",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_NETWORK_ID, session->network_id),
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_PEER, peer),
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_FORM, nethernet_signaling_form_name(session->form)));

    if (session->events.on_open != NULL) {
        session->events.on_open(session, session_user(session));
    }
}

static void session_on_message(void *context, const nethernet_channel channel, const uint8_t *data, const size_t size)
{
    nethernet_session *session = context;

    if (session->events.on_message != NULL) {
        session->events.on_message(session, channel, data, size, session_user(session));
    }
}

static void session_on_writable(void *context)
{
    /* Admission keeps the SCTP queue below its own limit, so writability is tracked by the session itself. */
    (void)context;
}

/* What the transport carried, layer by layer: where a stalled message stopped shows in the counters. */
static void session_log_transport(const nethernet_session *session)
{
    nethernet_log_category *const category = nethernet_worker_log_category(session->worker, NETHERNET_LOG_SESSION);

    if (!nethernet_log_enabled(category, NETHERNET_LOG_LEVEL_DEBUG)) {
        return;
    }

    nethernet_connection_metrics metrics;

    nethernet_connection_read_metrics(session->connection, &metrics);
    NETHERNET_LOG_FIELDS(category, NETHERNET_LOG_LEVEL_DEBUG, "session transport",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_NETWORK_ID, session->network_id),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_SCTP_PACKETS, metrics.sctp.packets),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_DATA_CHUNKS, metrics.sctp.data_chunks),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_DATA_BYTES, metrics.sctp.data_bytes),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_DUPLICATE_CHUNKS, metrics.sctp.duplicate_chunks),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_REFUSED_CHUNKS, metrics.sctp.refused_chunks),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_SCTP_PENDING_BYTES, metrics.sctp.reassembly_bytes),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_SEGMENTS, metrics.segments_received),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_SEGMENT_PENDING_BYTES, metrics.segment_bytes),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_MESSAGES_RECEIVED, metrics.messages_received),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_BYTES_RECEIVED, metrics.bytes_received),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_MESSAGES_SENT, metrics.messages_sent),
                         NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_BYTES_SENT, metrics.bytes_sent));
}

static void session_on_closed(void *context, const nethernet_close_reason reason)
{
    nethernet_session *session = context;
    nethernet_worker_untrack(session->worker, &session->operation);
    nethernet_atomic_u32_store(&session->closed, 1);
    NETHERNET_LOG_FIELDS(nethernet_worker_log_category(session->worker, NETHERNET_LOG_SESSION),
                         NETHERNET_LOG_LEVEL_INFO, "session closed",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_NETWORK_ID, session->network_id),
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_REASON, nethernet_close_reason_name(reason)));
    session_log_transport(session);

    if (session->events.on_closed != NULL) {
        session->events.on_closed(session, reason, session_user(session));
    }

    if (session->observer.on_closed != NULL) {
        session->observer.on_closed(session->observer.context, session, reason);
    }

    session->finish_task.run = session_finish_task;
    nethernet_worker_post(session->worker, &session->finish_task);
}

static void session_receive(void *context, const nethernet_ice_path path, const nethernet_address *source,
                            const uint8_t *data, const size_t size)
{
    nethernet_session *session = context;
    nethernet_connection_receive(session->connection, path, source, data, size, nethernet_session_now());
    nethernet_session_after_activity(session);
}

static void session_timer_expired(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_session_after_activity(context);
}

static void session_default_limits(nethernet_session_limits *limits, const nethernet_session_limits *given)
{
    nethernet_session_limits_init(limits);

    if (given == NULL) {
        return;
    }

    limits->handshake_timeout_ms =
        given->handshake_timeout_ms != 0 ? given->handshake_timeout_ms : limits->handshake_timeout_ms;
    limits->close_timeout_ms = given->close_timeout_ms != 0 ? given->close_timeout_ms : limits->close_timeout_ms;
    limits->send_queue_limit_bytes =
        given->send_queue_limit_bytes != 0 ? given->send_queue_limit_bytes : limits->send_queue_limit_bytes;
    limits->receive_window_bytes =
        given->receive_window_bytes != 0 ? given->receive_window_bytes : limits->receive_window_bytes;
    limits->receive_message_limit_bytes = given->receive_message_limit_bytes != 0 ? given->receive_message_limit_bytes
                                                                                  : limits->receive_message_limit_bytes;
    limits->max_message_size = given->max_message_size > 1 ? given->max_message_size : limits->max_message_size;
}

static nethernet_status session_build_connection(nethernet_session *session, const bool offerer)
{
    const nethernet_session_limits *limits = &session->limits;
    const nethernet_connection_config config = {
        .offerer = offerer,
        .dtls_profile = session->credentials->profile,
        .local_fingerprint = nethernet_certificate_fingerprint(session->credentials->certificate),
        .cookie_key = &session->credentials->cookie_key,
        .local_priority = nethernet_session_port_host_priority(session->port),
        .send_buffer_limit = 2 * (size_t)limits->send_queue_limit_bytes,
        .receive_buffer_limit = limits->receive_window_bytes,
        .message_limit = limits->receive_message_limit_bytes,
        .max_message_size = limits->max_message_size,
        .handshake_timeout_ms = limits->handshake_timeout_ms,
        .close_timeout_ms = limits->close_timeout_ms,
    };
    const nethernet_connection_callbacks callbacks = {
        .send_datagram = session_send_datagram,
        .on_open = session_on_open,
        .on_message = session_on_message,
        .on_writable = session_on_writable,
        .on_closed = session_on_closed,
        .context = session,
    };

    return nethernet_connection_create(session->allocator, &config, &callbacks, &session->connection);
}

static void session_abort(nethernet_worker_operation *operation)
{
    nethernet_session_fail(NETHERNET_CONTAINER_OF(operation, nethernet_session, operation), NETHERNET_CLOSE_LOCAL);
}

nethernet_status nethernet_session_create(const nethernet_session_setup *setup, nethernet_session **out_session)
{
    *out_session = NULL;

    if (setup == NULL || setup->port == NULL || setup->credentials == NULL ||
        (setup->network_id != NULL &&
         nethernet_bounded_length(setup->network_id, NETHERNET_TEXT_LIMIT) > NETHERNET_SESSION_NETWORK_ID_LIMIT)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_worker *worker = nethernet_session_port_worker(setup->port);
    const nethernet_allocator *allocator = setup->credentials->allocator;
    nethernet_session *session = nethernet_allocate_zeroed(allocator, sizeof(*session), _Alignof(nethernet_session));

    if (session == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    nethernet_atomic_u32_store(&session->references, 1);
    session->allocator = allocator;
    session->worker = worker;
    session->port = setup->port;
    session->credentials = setup->credentials;
    session->form = setup->form;
    session->observer = setup->observer;
    nethernet_session_port_retain(setup->port);
    nethernet_session_credentials_retain(setup->credentials);
    nethernet_timer_init(&session->timer, session_timer_expired, session);
    session_default_limits(&session->limits, setup->limits);

    if (setup->events != NULL) {
        session->events = *setup->events;
        nethernet_atomic_pointer_store(&session->user, setup->events->user);
    }

    const bool named = setup->network_id == NULL || NETHERNET_ARRAY_TEXT_COPY(session->network_id, setup->network_id);
    nethernet_status status = named ? session_build_connection(session, setup->offerer)
                                    : NETHERNET_STATUS_INVALID_ARGUMENT;
    session->relay_only = setup->relay_only;

    if (status == NETHERNET_STATUS_OK) {
        (void)nethernet_session_refresh_paths(session);

        if (session->relay_only) {
            nethernet_connection_remove_path(session->connection, NETHERNET_ICE_PATH_DIRECT);
        }
    }

    if (status == NETHERNET_STATUS_OK) {
        nethernet_ice_credentials local;
        nethernet_connection_local_credentials(session->connection, &local);
        status = nethernet_session_port_attach(setup->port, &session->endpoint, local.ufrag, session_receive, session);
        session->attached = status == NETHERNET_STATUS_OK;
    }

    if (status != NETHERNET_STATUS_OK) {
        session_destroy(session);

        return status;
    }

    nethernet_worker_track(worker, &session->operation, session_abort);
    *out_session = session;

    return NETHERNET_STATUS_OK;
}

bool nethernet_session_refresh_paths(nethernet_session *session)
{
    nethernet_ice_candidate relayed;

    if (session->relay_added || session->connection == NULL ||
        !nethernet_session_port_relayed_candidate(session->port, &relayed)) {
        return false;
    }

    session->relay_added = nethernet_connection_add_path(session->connection, NETHERNET_ICE_PATH_RELAY,
                                                         relayed.priority) == NETHERNET_STATUS_OK;

    return session->relay_added;
}

/* A relay-only session announces nothing but its relayed candidate, so its addresses stay private. */
static size_t session_candidates(const nethernet_session *session, nethernet_ice_candidate *out)
{
    if (session->relay_only) {
        return nethernet_session_port_relayed_candidate(session->port, out) ? 1u : 0u;
    }

    return nethernet_session_port_candidates(session->port, out, NETHERNET_SESSION_PORT_CANDIDATE_LIMIT);
}

nethernet_status nethernet_session_describe(nethernet_session *session,
                                            const nethernet_session_description *description, char *buffer,
                                            const size_t capacity, size_t *out_size)
{
    nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
    const nethernet_description contents = {
        .candidates = candidates,
        .candidate_count = description->trickle ? 0 : session_candidates(session, candidates),
        .identity = description->identity,
        .trickle = description->trickle,
    };

    return nethernet_connection_describe(session->connection, &contents, buffer, capacity, out_size);
}

nethernet_status nethernet_session_apply_remote(nethernet_session *session, const char *text, const size_t size)
{
    const nethernet_status status =
        nethernet_connection_apply_remote(session->connection, text, size, nethernet_session_now());

    if (status == NETHERNET_STATUS_OK) {
        nethernet_session_after_activity(session);
    }

    return status;
}

nethernet_status nethernet_session_add_remote_candidate(nethernet_session *session, const char *text, const size_t size)
{
    const nethernet_status status = nethernet_connection_add_candidate(session->connection, text, size);

    if (status == NETHERNET_STATUS_OK) {
        nethernet_session_after_activity(session);
    }

    return status;
}

size_t nethernet_session_local_candidates(const nethernet_session *session, nethernet_ice_candidate *out,
                                          const size_t capacity)
{
    nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
    size_t count = session_candidates(session, candidates);
    count = count < capacity ? count : capacity;
    memcpy(out, candidates, count * sizeof(nethernet_ice_candidate));

    return count;
}

nethernet_status nethernet_session_candidate_lines(const nethernet_session *session, char *buffer,
                                                   const size_t capacity, size_t *out_size)
{
    nethernet_ice_candidate candidates[NETHERNET_SESSION_PORT_CANDIDATE_LIMIT];
    nethernet_ice_credentials credentials;
    const size_t count = session_candidates(session, candidates);
    nethernet_connection_local_credentials(session->connection, &credentials);
    nethernet_text_builder text;
    nethernet_text_builder_init(&text, buffer, capacity);

    for (size_t index = 0; index < count; ++index) {
        char line[512];
        size_t size = 0;

        if (nethernet_sdp_candidate_format_signal(&candidates[index], (uint32_t)index + 1, credentials.ufrag, line,
                                                  sizeof(line), &size) != NETHERNET_STATUS_OK) {
            continue;
        }

        nethernet_text_builder_append_string(&text, index > 0 ? "\n" : "");
        nethernet_text_builder_append(&text, line, size);
    }

    *out_size = text.size;

    return nethernet_text_builder_finish(&text) ? NETHERNET_STATUS_OK : NETHERNET_STATUS_BUFFER_TOO_SMALL;
}

void nethernet_session_fail(nethernet_session *session, const nethernet_close_reason reason)
{
    nethernet_connection_fail(session->connection, reason);
    nethernet_session_after_activity(session);
}

bool nethernet_session_is_closed(const nethernet_session *session)
{
    return nethernet_atomic_u32_load(&session->closed) != 0;
}

nethernet_worker *nethernet_session_worker(const nethernet_session *session)
{
    return session->worker;
}
