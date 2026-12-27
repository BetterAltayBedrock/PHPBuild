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
 * @file listener_conversation.c
 * @brief Negotiations of the LAN and Xbox forms that may still receive candidates or an error from the player.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "api/listener/listener_record.h"
#include "api/session/session_control.h"
#include "core/address/address_compare.h"
#include "core/base/container_of.h"
#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "core/timing/timer_wheel.h"
#include "platform/runtime/worker.h"

#define CONVERSATION_LIMIT       1024u  /**< Negotiations followed at once. */
#define CONVERSATION_LIFETIME_MS 30000u /**< Time candidates are accepted after an answer. */
#define CONVERSATION_SWEEP_MS    5000u  /**< Interval between sweeps of finished negotiations. */
#define CONVERSATION_EARLY_LIMIT 32u    /**< Candidates kept while the session is being created. */
#define CONVERSATION_LINE_LIMIT  2048u  /**< Longest candidate kept while the session is being created. */

/** @brief Candidate that arrived before the session existed. */
typedef struct conversation_candidate {
    struct conversation_candidate *next; /**< Next candidate in arrival order. */
    size_t size;                         /**< Line size. */
    char line[];                         /**< Candidate line. */
} conversation_candidate;

/** @brief One negotiation. */
typedef struct listener_conversation {
    char peer[NETHERNET_LISTENER_PEER_LIMIT + 1]; /**< Network ID of the player. */
    nethernet_address source;                     /**< Address of the offer; unspecified for the Xbox form. */
    uint64_t connection_id;                       /**< Connection ID of the offer. */
    nethernet_session *session;                   /**< Session; holds a reference; null while it is being created. */
    uint64_t expires_ms;                          /**< End of the negotiation window. */
    conversation_candidate *early;                /**< Candidates waiting for the session, oldest first. */
    conversation_candidate *early_tail;           /**< Newest waiting candidate. */
    uint32_t early_count;                         /**< Waiting candidates. */
    bool cancelled;                               /**< The player sent CONNECTERROR before the session existed. */
} listener_conversation;

struct nethernet_listener_conversations {
    nethernet_timer sweep;                             /**< Periodic sweep. */
    size_t count;                                      /**< Negotiations followed. */
    listener_conversation entries[CONVERSATION_LIMIT]; /**< Negotiations. */
};

/** @brief Signal forwarded to the worker of a session. */
typedef struct conversation_task {
    nethernet_worker_task task;           /**< Queue entry; first member. */
    const nethernet_allocator *allocator; /**< Provider. */
    nethernet_session *session;           /**< Session; holds a reference. */
    nethernet_negotiation_kind kind;      /**< CANDIDATEADD or CONNECTERROR. */
    size_t size;                          /**< Candidate size. */
    char candidate[];                     /**< Candidate line. */
} conversation_task;

static void conversation_drop_early(const nethernet_allocator *allocator, listener_conversation *entry)
{
    while (entry->early != NULL) {
        conversation_candidate *candidate = entry->early;
        entry->early = candidate->next;
        nethernet_release(allocator, candidate, sizeof(*candidate) + candidate->size);
    }

    entry->early_tail = NULL;
    entry->early_count = 0;
}

static void conversation_forget(const nethernet_allocator *allocator, nethernet_listener_conversations *table,
                                const size_t index)
{
    conversation_drop_early(allocator, &table->entries[index]);
    nethernet_session_release(table->entries[index].session);
    table->entries[index] = table->entries[--table->count];
}

static void conversation_sweep(nethernet_timer *timer, void *context)
{
    const nethernet_listener *listener = context;
    nethernet_listener_conversations *table = listener->conversations;
    const uint64_t now = nethernet_monotonic_clock_now_ms();

    for (size_t index = table->count; index > 0; --index) {
        if (table->entries[index - 1].expires_ms <= now) {
            conversation_forget(listener->allocator, table, index - 1);
        }
    }

    nethernet_timer_wheel_arm(nethernet_worker_timers(listener->slots[0].worker), timer, now + CONVERSATION_SWEEP_MS);
}

static size_t conversation_find(const nethernet_listener_conversations *table, const char *peer,
                                const uint64_t connection_id)
{
    for (size_t index = 0; index < table->count; ++index) {
        const listener_conversation *entry = &table->entries[index];

        if (entry->connection_id == connection_id && strcmp(entry->peer, peer) == 0) {
            return index;
        }
    }

    return SIZE_MAX;
}

static void conversation_task_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    conversation_task *forward = NETHERNET_CONTAINER_OF(task, conversation_task, task);

    if (!nethernet_session_is_closed(forward->session)) {
        if (forward->kind == NETHERNET_NEGOTIATION_CANDIDATE_ADD) {
            (void)nethernet_session_add_remote_candidate(forward->session, forward->candidate, forward->size);
        } else {
            nethernet_session_fail(forward->session, NETHERNET_CLOSE_SIGNALING_FAILED);
        }
    }

    nethernet_session_release(forward->session);
    nethernet_release(forward->allocator, forward, sizeof(*forward) + forward->size);
}

nethernet_status nethernet_listener_conversations_open(nethernet_listener *listener, nethernet_worker *worker)
{
    if (listener->conversations != NULL) {
        return NETHERNET_STATUS_OK;
    }

    nethernet_listener_conversations *table =
        nethernet_allocate_zeroed(listener->allocator, sizeof(*table), _Alignof(nethernet_listener_conversations));

    if (table == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    listener->conversations = table;
    nethernet_timer_init(&table->sweep, conversation_sweep, listener);
    nethernet_timer_wheel_arm(nethernet_worker_timers(worker), &table->sweep,
                              nethernet_monotonic_clock_now_ms() + CONVERSATION_SWEEP_MS);

    return NETHERNET_STATUS_OK;
}

void nethernet_listener_conversations_close(nethernet_listener *listener)
{
    nethernet_listener_conversations *table = listener->conversations;

    if (table == NULL) {
        return;
    }

    nethernet_timer_wheel_cancel(nethernet_worker_timers(listener->slots[0].worker), &table->sweep);

    while (table->count > 0) {
        conversation_forget(listener->allocator, table, table->count - 1);
    }

    nethernet_release(listener->allocator, table, sizeof(*table));
    listener->conversations = NULL;
}

bool nethernet_listener_conversation_known(const nethernet_listener *listener, const char *peer,
                                           const uint64_t connection_id)
{
    return listener->conversations != NULL &&
           conversation_find(listener->conversations, peer, connection_id) != SIZE_MAX;
}

static listener_conversation *conversation_insert(nethernet_listener *listener, const char *peer,
                                                  const nethernet_address *source, const uint64_t connection_id)
{
    nethernet_listener_conversations *table = listener->conversations;

    if (table == NULL || nethernet_bounded_length(peer, NETHERNET_TEXT_LIMIT) > NETHERNET_LISTENER_PEER_LIMIT) {
        return NULL;
    }

    if (table->count == CONVERSATION_LIMIT) {
        conversation_forget(listener->allocator, table, 0);
    }

    listener_conversation *entry = &table->entries[table->count];
    memset(entry, 0, sizeof(*entry));

    if (!NETHERNET_ARRAY_TEXT_COPY(entry->peer, peer)) {
        return NULL;
    }

    table->count++;
    entry->source = *source;
    entry->connection_id = connection_id;
    entry->expires_ms = nethernet_monotonic_clock_now_ms() + CONVERSATION_LIFETIME_MS;

    return entry;
}

static void conversation_post(nethernet_listener *listener, nethernet_session *session,
                              const nethernet_negotiation_kind kind, const char *candidate, const size_t size)
{
    conversation_task *forward =
        nethernet_allocate(listener->allocator, sizeof(*forward) + size, _Alignof(conversation_task));

    if (forward == NULL) {
        return;
    }

    forward->task.run = conversation_task_run;
    forward->allocator = listener->allocator;
    forward->session = session;
    forward->kind = kind;
    forward->size = size;

    if (size > 0) {
        memcpy(forward->candidate, candidate, size);
    }

    nethernet_session_retain(session);
    nethernet_worker_post(nethernet_session_worker(session), &forward->task);
}

void nethernet_listener_conversation_begin(nethernet_listener *listener, const char *peer,
                                           const nethernet_address *source, const uint64_t connection_id)
{
    if (!nethernet_listener_conversation_known(listener, peer, connection_id)) {
        (void)conversation_insert(listener, peer, source, connection_id);
    }
}

void nethernet_listener_conversation_end(nethernet_listener *listener, const char *peer, const uint64_t connection_id)
{
    nethernet_listener_conversations *table = listener->conversations;
    const size_t index = table != NULL ? conversation_find(table, peer, connection_id) : SIZE_MAX;

    if (index != SIZE_MAX && table->entries[index].session == NULL) {
        conversation_forget(listener->allocator, table, index);
    }
}

/* Candidates that arrived while the session was being created follow the answer, in arrival order. */
void nethernet_listener_conversation_add(nethernet_listener *listener, const char *peer,
                                         const nethernet_address *source, const uint64_t connection_id,
                                         nethernet_session *session)
{
    nethernet_listener_conversations *table = listener->conversations;
    const size_t index = table != NULL ? conversation_find(table, peer, connection_id) : SIZE_MAX;
    listener_conversation *entry =
        index != SIZE_MAX ? &table->entries[index] : conversation_insert(listener, peer, source, connection_id);

    if (entry == NULL || entry->session != NULL) {
        return;
    }

    nethernet_session_retain(session);
    entry->session = session;
    entry->expires_ms = nethernet_monotonic_clock_now_ms() + CONVERSATION_LIFETIME_MS;

    for (const conversation_candidate *candidate = entry->early; candidate != NULL; candidate = candidate->next) {
        conversation_post(listener, session, NETHERNET_NEGOTIATION_CANDIDATE_ADD, candidate->line, candidate->size);
    }

    conversation_drop_early(listener->allocator, entry);

    if (entry->cancelled) {
        conversation_post(listener, session, NETHERNET_NEGOTIATION_CONNECT_ERROR, NULL, 0);
        conversation_forget(listener->allocator, table, (size_t)(entry - table->entries));
    }
}

static void conversation_keep_early(nethernet_listener *listener, listener_conversation *entry,
                                    const nethernet_negotiation_signal *signal)
{
    if (signal->kind == NETHERNET_NEGOTIATION_CONNECT_ERROR) {
        entry->cancelled = true;

        return;
    }

    if (entry->early_count == CONVERSATION_EARLY_LIMIT || signal->data_size > CONVERSATION_LINE_LIMIT) {
        return;
    }

    conversation_candidate *candidate = nethernet_allocate(listener->allocator, sizeof(*candidate) + signal->data_size,
                                                           _Alignof(conversation_candidate));

    if (candidate == NULL) {
        return;
    }

    candidate->next = NULL;
    candidate->size = signal->data_size;

    if (signal->data_size > 0) {
        memcpy(candidate->line, signal->data, signal->data_size);
    }

    if (entry->early_tail != NULL) {
        entry->early_tail->next = candidate;
    } else {
        entry->early = candidate;
    }

    entry->early_tail = candidate;
    ++entry->early_count;
}

void nethernet_listener_conversation_forward(nethernet_listener *listener, const char *peer,
                                             const nethernet_address *source,
                                             const nethernet_negotiation_signal *signal)
{
    nethernet_listener_conversations *table = listener->conversations;
    const size_t index = table != NULL ? conversation_find(table, peer, signal->connection_id) : SIZE_MAX;
    const bool forwarded =
        signal->kind == NETHERNET_NEGOTIATION_CANDIDATE_ADD || signal->kind == NETHERNET_NEGOTIATION_CONNECT_ERROR;

    if (index == SIZE_MAX || !forwarded) {
        return;
    }

    listener_conversation *entry = &table->entries[index];

    if (!nethernet_address_same_ip(&entry->source, source)) {
        return;
    }

    if (entry->session == NULL) {
        conversation_keep_early(listener, entry, signal);

        return;
    }

    const size_t size = signal->kind == NETHERNET_NEGOTIATION_CANDIDATE_ADD ? signal->data_size : 0;
    conversation_post(listener, entry->session, signal->kind, signal->data, size);

    if (signal->kind == NETHERNET_NEGOTIATION_CONNECT_ERROR) {
        conversation_forget(listener->allocator, table, index);
    }
}
