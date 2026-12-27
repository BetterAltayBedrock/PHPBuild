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
 * @file xbox_dial_note.c
 * @brief Lifetime of an Xbox dial and the notes its two halves send each other across workers.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "api/dial/xbox_dial_record.h"
#include "api/session/session_control.h"
#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "security/crypto/secure_zero.h"
#include "signaling/xbox/account/xbox_account_record.h"

/* Request for the other half, followed by its payload. */
typedef struct xbox_dial_note {
    nethernet_worker_task task;         /* Queue entry; first member. */
    nethernet_xbox_dial_job *job;       /* Dial; holds a reference. */
    nethernet_xbox_dial_note_kind kind; /* Request. */
    size_t size;                        /* Payload size. */
    uint64_t payload[];                 /* Payload, aligned for the structures a note carries. */
} xbox_dial_note;

void nethernet_xbox_dial_retain(nethernet_xbox_dial_job *job)
{
    (void)nethernet_atomic_u32_fetch_add(&job->references, 1);
}

void nethernet_xbox_dial_release(nethernet_xbox_dial_job *job)
{
    if (nethernet_atomic_u32_fetch_sub(&job->references, 1) != 1) {
        return;
    }

    nethernet_xbox_account *account = job->account;
    nethernet_release(account->allocator, job, sizeof(*job));
    nethernet_xbox_account_release(account);
}

static void note_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    xbox_dial_note *note = NETHERNET_CONTAINER_OF(task, xbox_dial_note, task);
    nethernet_xbox_dial_job *job = note->job;
    const size_t size = note->size;

    if (worker == job->session_worker && note->kind <= NETHERNET_XBOX_DIAL_NOTE_SERVERS) {
        nethernet_xbox_dial_session_note(job, note->kind, note->payload, size);
    } else if (worker == job->control_worker && note->kind > NETHERNET_XBOX_DIAL_NOTE_SERVERS) {
        nethernet_xbox_dial_control_note(job, note->kind, (const char *)note->payload, size);
    }

    /* Payloads carry relay credentials and identity material. */
    nethernet_secure_zero(note->payload, size);
    nethernet_release(job->account->allocator, note, sizeof(*note) + size);
    nethernet_xbox_dial_release(job);
}

bool nethernet_xbox_dial_note_post(nethernet_xbox_dial_job *job, nethernet_worker *worker,
                                   const nethernet_xbox_dial_note_kind kind, const void *data, const size_t size)
{
    xbox_dial_note *note = nethernet_allocate(job->account->allocator, sizeof(*note) + size, _Alignof(xbox_dial_note));

    if (note == NULL) {
        return false;
    }

    note->task = (nethernet_worker_task){.run = note_run};
    note->job = job;
    note->kind = kind;
    note->size = size;

    if (size > 0) {
        memcpy(note->payload, data, size);
    }

    nethernet_xbox_dial_retain(job);
    nethernet_worker_post(worker, &note->task);

    return true;
}

static void note_fail_run(nethernet_worker_task *task, nethernet_worker *worker)
{
    (void)worker;
    nethernet_xbox_dial_job *job = NETHERNET_CONTAINER_OF(task, nethernet_xbox_dial_job, fail_task);

    if (job->transport.session != NULL) {
        nethernet_session_fail(job->transport.session,
                               (nethernet_close_reason)nethernet_atomic_u32_load(&job->fail_reason));
    }

    nethernet_xbox_dial_release(job);
}

void nethernet_xbox_dial_request_fail(nethernet_xbox_dial_job *job, const nethernet_close_reason reason)
{
    uint32_t none = 0;

    if (!nethernet_atomic_u32_compare_exchange(&job->fail_reason, &none, (uint32_t)reason)) {
        return;
    }

    nethernet_xbox_dial_retain(job);
    job->fail_task.run = note_fail_run;
    nethernet_worker_post(job->session_worker, &job->fail_task);
}
