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
 * @file sctp_association_teardown.c
 * @brief SCTP association teardown: graceful SHUTDOWN sequence and ABORT.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_association_record.h"
#include "transport/sctp/sctp_constants.h"

static void teardown_send_shutdown(nethernet_sctp_association *association)
{
    const uint32_t cumulative = association->tracker.cumulative_tsn;
    const uint8_t value[4] = {
        (uint8_t)(cumulative >> 24),
        (uint8_t)(cumulative >> 16),
        (uint8_t)(cumulative >> 8),
        (uint8_t)cumulative,
    };
    nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_SHUTDOWN, 0, value,
                                          sizeof(value));
}

static void teardown_send_shutdown_ack(nethernet_sctp_association *association)
{
    nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_SHUTDOWN_ACK, 0,
                                          NULL, 0);
}

static void teardown_enter(nethernet_sctp_association *association, const nethernet_sctp_state state)
{
    association->state = state;
    association->t3_deadline = NETHERNET_NO_DEADLINE;
    association->heartbeat_deadline = NETHERNET_NO_DEADLINE;
    association->t2_deadline = association->now_ms + association->rto.timeout;

    if (state == NETHERNET_SCTP_STATE_SHUTDOWN_SENT) {
        teardown_send_shutdown(association);
    } else {
        teardown_send_shutdown_ack(association);
    }
}

void nethernet_sctp_association_progress_shutdown(nethernet_sctp_association *association, const bool data_received)
{
    const bool drained = association->outbound.head == NULL;

    switch (association->state) {
    case NETHERNET_SCTP_STATE_SHUTDOWN_PENDING:
        if (drained) {
            teardown_enter(association, NETHERNET_SCTP_STATE_SHUTDOWN_SENT);
        }

        break;
    case NETHERNET_SCTP_STATE_SHUTDOWN_RECEIVED:
        if (drained) {
            teardown_enter(association, NETHERNET_SCTP_STATE_SHUTDOWN_ACK_SENT);
        }

        break;
    case NETHERNET_SCTP_STATE_SHUTDOWN_SENT:
        if (data_received) {
            teardown_send_shutdown(association);
            association->t2_deadline = association->now_ms + association->rto.timeout;
        }

        break;
    default:
        break;
    }
}

void nethernet_sctp_association_on_abort(nethernet_sctp_association *association)
{
    if (association->state != NETHERNET_SCTP_STATE_CLOSED || association->peer_known) {
        nethernet_sctp_association_finish(association, NETHERNET_STATUS_CONNECTION_RESET);
    }
}

void nethernet_sctp_association_on_shutdown(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    if (chunk->size != 4) {
        return;
    }

    const uint32_t cumulative = (uint32_t)chunk->value[0] << 24 | (uint32_t)chunk->value[1] << 16 |
                                (uint32_t)chunk->value[2] << 8 | (uint32_t)chunk->value[3];

    switch (association->state) {
    case NETHERNET_SCTP_STATE_ESTABLISHED:
    case NETHERNET_SCTP_STATE_SHUTDOWN_PENDING:
        nethernet_sctp_association_acknowledge_cumulative(association, cumulative);
        association->state = NETHERNET_SCTP_STATE_SHUTDOWN_RECEIVED;

        break;
    case NETHERNET_SCTP_STATE_SHUTDOWN_RECEIVED:
        nethernet_sctp_association_acknowledge_cumulative(association, cumulative);

        break;
    case NETHERNET_SCTP_STATE_SHUTDOWN_SENT:
        teardown_enter(association, NETHERNET_SCTP_STATE_SHUTDOWN_ACK_SENT);

        break;
    default:
        break;
    }
}

void nethernet_sctp_association_on_shutdown_ack(nethernet_sctp_association *association)
{
    if (association->state == NETHERNET_SCTP_STATE_SHUTDOWN_SENT ||
        association->state == NETHERNET_SCTP_STATE_SHUTDOWN_ACK_SENT) {
        nethernet_sctp_association_send_chunk(association, association->peer_tag,
                                              NETHERNET_SCTP_CHUNK_SHUTDOWN_COMPLETE, 0, NULL, 0);
        nethernet_sctp_association_finish(association, NETHERNET_STATUS_OK);
    }
}

void nethernet_sctp_association_on_shutdown_complete(nethernet_sctp_association *association)
{
    if (association->state == NETHERNET_SCTP_STATE_SHUTDOWN_ACK_SENT) {
        nethernet_sctp_association_finish(association, NETHERNET_STATUS_OK);
    }
}

void nethernet_sctp_association_t2_expired(nethernet_sctp_association *association)
{
    if (++association->errors > NETHERNET_SCTP_ASSOCIATION_RETRANSMISSIONS) {
        nethernet_sctp_association_fail(association, NETHERNET_STATUS_TIMED_OUT);

        return;
    }

    nethernet_sctp_rto_back_off(&association->rto);
    association->t2_deadline = association->now_ms + association->rto.timeout;

    if (association->state == NETHERNET_SCTP_STATE_SHUTDOWN_SENT) {
        teardown_send_shutdown(association);
    } else if (association->state == NETHERNET_SCTP_STATE_SHUTDOWN_ACK_SENT) {
        teardown_send_shutdown_ack(association);
    } else {
        association->t2_deadline = NETHERNET_NO_DEADLINE;
    }
}
