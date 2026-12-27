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
 * @file sctp_association_reconfig.c
 * @brief SCTP association stream resets: outgoing requests, responses and the peer requests (RFC 6525).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "transport/sctp/sctp_association_record.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_serial.h"

static bool reconfig_contains(const uint16_t *streams, const size_t count, const uint16_t stream)
{
    for (size_t index = 0; index < count; ++index) {
        if (streams[index] == stream) {
            return true;
        }
    }

    return false;
}

nethernet_status nethernet_sctp_association_reset_stream(nethernet_sctp_association *association, const uint16_t stream,
                                                         const uint64_t now_ms)
{
    nethernet_sctp_reconfig_state *reconfig = &association->reconfig;

    if (association->terminated || association->state != NETHERNET_SCTP_STATE_ESTABLISHED ||
        !association->peer_reconfig) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    if (reconfig_contains(reconfig->pending_streams, reconfig->pending_count, stream) ||
        (reconfig->in_flight && reconfig_contains(reconfig->in_flight_streams, reconfig->in_flight_count, stream))) {
        return NETHERNET_STATUS_OK;
    }

    if (reconfig->pending_count == NETHERNET_SCTP_RESET_STREAM_LIMIT) {
        return NETHERNET_STATUS_LIMIT_REACHED;
    }

    reconfig->pending_streams[reconfig->pending_count++] = stream;
    association->now_ms = now_ms;
    nethernet_sctp_association_flush(association);

    return NETHERNET_STATUS_OK;
}

static void reconfig_answer(nethernet_sctp_association *association, const uint32_t sequence, const uint32_t result)
{
    association->reconfig.response_pending = true;
    association->reconfig.response = (nethernet_sctp_reconfig_response){.sequence = sequence, .result = result};
}

static void reconfig_perform(nethernet_sctp_association *association,
                             const nethernet_sctp_reconfig_parameter *parameter)
{
    if (parameter->stream_count == 0) {
        nethernet_sctp_stream_table_release(&association->reassembly.expected);
        association->callbacks.on_stream_reset(association->callbacks.context, NETHERNET_SCTP_ALL_STREAMS);

        return;
    }

    for (size_t index = 0; index < parameter->stream_count && !association->terminated; ++index) {
        const uint16_t stream =
            (uint16_t)(((unsigned)parameter->streams[2 * index] << 8) | (unsigned)parameter->streams[(2 * index) + 1]);
        nethernet_sctp_reassembly_reset_stream(&association->reassembly, stream);
        association->callbacks.on_stream_reset(association->callbacks.context, stream);
    }
}

static void reconfig_on_request(nethernet_sctp_association *association,
                                const nethernet_sctp_reconfig_parameter *parameter)
{
    nethernet_sctp_reconfig_state *reconfig = &association->reconfig;

    if (parameter->sequence == reconfig->peer_expected - 1) {
        reconfig_answer(association, parameter->sequence, reconfig->peer_last_result);

        return;
    }

    if (parameter->sequence != reconfig->peer_expected) {
        reconfig_answer(association, parameter->sequence, NETHERNET_SCTP_RECONFIG_BAD_SEQUENCE);

        return;
    }

    if (parameter->kind == NETHERNET_SCTP_RECONFIG_OUTGOING_RESET &&
        !nethernet_sctp_tsn_not_after(parameter->last_tsn, association->tracker.cumulative_tsn)) {
        reconfig_answer(association, parameter->sequence, NETHERNET_SCTP_RECONFIG_IN_PROGRESS);

        return;
    }

    uint32_t result = NETHERNET_SCTP_RECONFIG_DENIED;

    if (parameter->kind == NETHERNET_SCTP_RECONFIG_OUTGOING_RESET) {
        result = NETHERNET_SCTP_RECONFIG_PERFORMED;
        reconfig_perform(association, parameter);
    }

    ++reconfig->peer_expected;
    reconfig->peer_last_result = result;
    reconfig_answer(association, parameter->sequence, result);
}

static void reconfig_on_response(nethernet_sctp_association *association,
                                 const nethernet_sctp_reconfig_parameter *parameter)
{
    nethernet_sctp_reconfig_state *reconfig = &association->reconfig;

    if (!reconfig->in_flight || parameter->sequence != reconfig->next_request) {
        return;
    }

    if (parameter->result == NETHERNET_SCTP_RECONFIG_IN_PROGRESS) {
        reconfig->deadline = association->now_ms + association->rto.timeout;

        return;
    }

    if (parameter->result == NETHERNET_SCTP_RECONFIG_PERFORMED ||
        parameter->result == NETHERNET_SCTP_RECONFIG_NOTHING_TO_DO) {
        for (size_t index = 0; index < reconfig->in_flight_count; ++index) {
            nethernet_sctp_stream_table_set(&association->outbound.outgoing, reconfig->in_flight_streams[index], 0);
        }
    }

    reconfig->in_flight = false;
    reconfig->resend = false;
    reconfig->in_flight_count = 0;
    reconfig->deadline = NETHERNET_NO_DEADLINE;
    ++reconfig->next_request;
}

void nethernet_sctp_association_on_reconfig(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    nethernet_sctp_reconfig_parameter parameters[NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT];
    size_t count = 0;

    if (association->state < NETHERNET_SCTP_STATE_ESTABLISHED ||
        nethernet_sctp_reconfig_chunk_parse(chunk, parameters, &count) != NETHERNET_STATUS_OK) {
        return;
    }

    for (size_t index = 0; index < count && index < NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT && !association->terminated;
         ++index) {
        if (parameters[index].kind == NETHERNET_SCTP_RECONFIG_RESPONSE) {
            reconfig_on_response(association, &parameters[index]);
        } else {
            reconfig_on_request(association, &parameters[index]);
        }
    }
}

void nethernet_sctp_association_write_reconfig(nethernet_sctp_association *association,
                                               nethernet_sctp_packet_writer *writer)
{
    enum { largest_chunk = NETHERNET_SCTP_CHUNK_HEADER_SIZE + 16 + (2 * NETHERNET_SCTP_RESET_STREAM_LIMIT) + 12 };
    nethernet_sctp_reconfig_state *reconfig = &association->reconfig;
    const bool fresh = !reconfig->in_flight && reconfig->pending_count > 0;

    if (fresh) {
        memcpy(reconfig->in_flight_streams, reconfig->pending_streams, reconfig->pending_count * sizeof(uint16_t));
        reconfig->in_flight_count = reconfig->pending_count;
        reconfig->pending_count = 0;
        reconfig->in_flight = true;
        reconfig->in_flight_last_tsn = nethernet_sctp_outbound_queue_last_tsn(&association->outbound);
    }

    const bool request = fresh || (reconfig->in_flight && reconfig->resend);

    if (!request && !reconfig->response_pending) {
        return;
    }

    if (nethernet_sctp_packet_writer_room(writer) < largest_chunk) {
        nethernet_sctp_association_emit(association, writer);
        nethernet_sctp_packet_writer_begin(writer, writer->bytes.data, association->peer_tag);
    }

    const nethernet_sctp_reset_request outgoing = {
        .sequence = reconfig->next_request,
        .last_response = reconfig->peer_expected - 1,
        .last_tsn = reconfig->in_flight_last_tsn,
        .streams = reconfig->in_flight_streams,
        .stream_count = reconfig->in_flight_count,
    };
    nethernet_sctp_reconfig_chunk_write(writer, reconfig->response_pending ? &reconfig->response : NULL,
                                        request ? &outgoing : NULL);
    reconfig->response_pending = false;

    if (request) {
        reconfig->resend = false;
        reconfig->deadline = association->now_ms + association->rto.timeout;
    }
}

void nethernet_sctp_association_reconfig_expired(nethernet_sctp_association *association)
{
    association->reconfig.deadline = NETHERNET_NO_DEADLINE;

    if (!association->reconfig.in_flight) {
        return;
    }

    if (++association->errors > NETHERNET_SCTP_ASSOCIATION_RETRANSMISSIONS) {
        nethernet_sctp_association_fail(association, NETHERNET_STATUS_TIMED_OUT);

        return;
    }

    association->reconfig.resend = true;
    nethernet_sctp_association_flush(association);
}
