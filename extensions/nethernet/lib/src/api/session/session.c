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
 * @file session.c
 * @brief Public session operations callable from any thread.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "api/session/session_record.h"
#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "platform/runtime/worker.h"

/** @brief Message posted to the worker by another thread. */
typedef struct session_send_task {
    nethernet_worker_task task; /**< Queue entry; first member. */
    nethernet_session *session; /**< Target; holds a reference. */
    nethernet_channel channel;  /**< Channel. */
    size_t size;                /**< Payload size. */
    uint8_t data[];             /**< Payload. */
} session_send_task;

void nethernet_session_limits_init(nethernet_session_limits *limits)
{
    if (limits == NULL) {
        return;
    }

    *limits = (nethernet_session_limits){
        .handshake_timeout_ms = 15000,
        .close_timeout_ms = 3000,
        .send_queue_limit_bytes = 4u * 1024u * 1024u,
        .receive_window_bytes = 1024u * 1024u,
        .receive_message_limit_bytes = 2560000u,
        .max_message_size = 262144u,
    };
}

nethernet_status nethernet_session_send_on_worker(nethernet_session *session, const nethernet_channel channel,
                                                  const nethernet_sctp_payload_part *parts, const size_t part_count)
{
    const nethernet_status status =
        nethernet_connection_send(session->connection, channel, parts, part_count, nethernet_session_now());

    if (status == NETHERNET_STATUS_WOULD_BLOCK || status == NETHERNET_STATUS_OUT_OF_MEMORY) {
        nethernet_connection_fail(session->connection, NETHERNET_CLOSE_OVERLOADED);
    }

    nethernet_session_after_activity(session);

    return status;
}

static void session_send_task_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    session_send_task *message = NETHERNET_CONTAINER_OF(task, session_send_task, task);
    nethernet_session *session = message->session;
    nethernet_atomic_u64_fetch_sub(&session->queued_bytes, message->size);

    if (nethernet_atomic_u32_load(&session->closed) == 0) {
        const nethernet_sctp_payload_part part = {.data = message->data, .size = message->size};
        nethernet_session_send_on_worker(session, message->channel, &part, 1);
    }

    nethernet_release(session->allocator, message, sizeof(*message) + message->size);
    nethernet_session_release(session);
}

static nethernet_status session_admit(nethernet_session *session, const nethernet_channel channel, const size_t size)
{
    if (nethernet_atomic_u32_load(&session->open) == 0 || nethernet_atomic_u32_load(&session->closed) != 0 ||
        nethernet_atomic_u32_load(&session->close_requested) != 0) {
        return NETHERNET_STATUS_CLOSED;
    }

    const uint64_t limit = nethernet_atomic_u64_load(channel == NETHERNET_CHANNEL_RELIABLE
                                                         ? &session->reliable_limit
                                                         : &session->unreliable_limit);

    if (size > limit) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    const uint64_t pending =
        nethernet_atomic_u64_load(&session->buffered_bytes) + nethernet_atomic_u64_load(&session->queued_bytes);

    if (pending + size > session->limits.send_queue_limit_bytes) {
        nethernet_atomic_u32_store(&session->wants_writable, 1);

        return NETHERNET_STATUS_WOULD_BLOCK;
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_session_send_parts(nethernet_session *session, const nethernet_channel channel,
                                              const nethernet_bytes *parts, const size_t part_count)
{
    if (session == NULL || (channel != NETHERNET_CHANNEL_RELIABLE && channel != NETHERNET_CHANNEL_UNRELIABLE) ||
        (parts == NULL && part_count > 0) || part_count > NETHERNET_SESSION_PART_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    size_t size = 0;
    nethernet_sctp_payload_part pieces[NETHERNET_SESSION_PART_LIMIT];

    for (size_t index = 0; index < part_count; ++index) {
        if (parts[index].data == NULL && parts[index].size > 0) {
            return NETHERNET_STATUS_INVALID_ARGUMENT;
        }

        pieces[index] = (nethernet_sctp_payload_part){.data = parts[index].data, .size = parts[index].size};
        size += parts[index].size;
    }

    const nethernet_status status = session_admit(session, channel, size);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    if (nethernet_worker_is_current(session->worker)) {
        return nethernet_session_send_on_worker(session, channel, pieces, part_count);
    }

    session_send_task *message =
        nethernet_allocate(session->allocator, sizeof(*message) + size, _Alignof(session_send_task));

    if (message == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    *message = (session_send_task){
        .task = {.run = session_send_task_run},
        .session = session,
        .channel = channel,
        .size = size,
    };
    size_t offset = 0;

    for (size_t index = 0; index < part_count; ++index) {
        if (parts[index].size > 0) {
            memcpy(message->data + offset, parts[index].data, parts[index].size);
            offset += parts[index].size;
        }
    }

    nethernet_atomic_u64_fetch_add(&session->queued_bytes, size);
    nethernet_session_retain(session);
    nethernet_worker_post(session->worker, &message->task);

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_session_send(nethernet_session *session, const nethernet_channel channel, const void *data,
                                        const size_t size)
{
    const nethernet_bytes part = {.data = data, .size = size};

    return nethernet_session_send_parts(session, channel, &part, 1);
}

static void session_close_on_worker(nethernet_session *session)
{
    nethernet_connection_close(session->connection, nethernet_session_now());
    nethernet_session_after_activity(session);
}

static void session_close_task_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_session *session = NETHERNET_CONTAINER_OF(task, nethernet_session, close_task);
    session_close_on_worker(session);
    nethernet_session_release(session);
}

void nethernet_session_close(nethernet_session *session)
{
    if (session == NULL || nethernet_atomic_u32_exchange(&session->close_requested, 1) != 0) {
        return;
    }

    if (nethernet_worker_is_current(session->worker)) {
        session_close_on_worker(session);

        return;
    }

    nethernet_session_retain(session);
    session->close_task.run = session_close_task_run;
    nethernet_worker_post(session->worker, &session->close_task);
}

void nethernet_session_set_user(nethernet_session *session, void *user)
{
    nethernet_atomic_pointer_store(&session->user, user);
}

void *nethernet_session_user(const nethernet_session *session)
{
    return nethernet_atomic_pointer_load(&session->user);
}

nethernet_signaling_form nethernet_session_form(const nethernet_session *session)
{
    return session->form;
}

nethernet_address nethernet_session_remote_address(const nethernet_session *session)
{
    return session->remote;
}

const char *nethernet_session_network_id(const nethernet_session *session)
{
    return session->network_id;
}

void nethernet_session_read_metrics(const nethernet_session *session, nethernet_session_metrics *out_metrics)
{
    nethernet_connection_metrics metrics;
    nethernet_connection_read_metrics(session->connection, &metrics);
    *out_metrics = (nethernet_session_metrics){
        .round_trip_ms = metrics.round_trip_ms,
        .send_queue_bytes = metrics.send_queue_bytes,
        .messages_received = metrics.messages_received,
        .messages_sent = metrics.messages_sent,
        .bytes_received = metrics.bytes_received,
        .bytes_sent = metrics.bytes_sent,
    };
}

const char *nethernet_signaling_form_name(const nethernet_signaling_form form)
{
    static const char *const names[] = {
        [NETHERNET_SIGNALING_ENDPOINT] = "endpoint",
        [NETHERNET_SIGNALING_LAN] = "lan",
        [NETHERNET_SIGNALING_XBOX] = "xbox",
    };

    return (size_t)form < sizeof(names) / sizeof(names[0]) ? names[form] : "unknown";
}
