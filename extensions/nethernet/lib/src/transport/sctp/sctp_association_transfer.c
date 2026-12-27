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
 * @file sctp_association_transfer.c
 * @brief SCTP association data transfer: DATA, SACK, FORWARD TSN, packet assembly and retransmission.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "transport/sctp/sctp_association_record.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_data_chunk.h"

static bool transfer_receives_data(const nethernet_sctp_association *association)
{
    return association->state == NETHERNET_SCTP_STATE_ESTABLISHED ||
           association->state == NETHERNET_SCTP_STATE_SHUTDOWN_PENDING ||
           association->state == NETHERNET_SCTP_STATE_SHUTDOWN_SENT;
}

static bool transfer_sends_data(const nethernet_sctp_association *association)
{
    return association->state == NETHERNET_SCTP_STATE_ESTABLISHED ||
           association->state == NETHERNET_SCTP_STATE_SHUTDOWN_PENDING ||
           association->state == NETHERNET_SCTP_STATE_SHUTDOWN_RECEIVED;
}

static bool transfer_acknowledges(const nethernet_sctp_association *association)
{
    return transfer_sends_data(association) || association->state == NETHERNET_SCTP_STATE_SHUTDOWN_SENT;
}

/* Tells whether a chunk that arrived out of order may be held. */
static bool transfer_has_room(const nethernet_sctp_association *association, const size_t size)
{
    const nethernet_sctp_reassembly *reassembly = &association->reassembly;

    return reassembly->fragment_count < NETHERNET_SCTP_REASSEMBLY_FRAGMENT_LIMIT &&
           reassembly->buffered_bytes + nethernet_sctp_reassembly_cost(size) <=
               association->config.receive_buffer_limit;
}

/* Tells whether a chunk that arrived in order may be held. What is held in order is only the message being received, so
   an honest peer stays within the room for the chunks out of order plus one message of the largest size. */
static bool transfer_has_room_in_order(const nethernet_sctp_association *association, const size_t size)
{
    const nethernet_sctp_reassembly *reassembly = &association->reassembly;
    const size_t largest_message = association->config.max_incoming_size +
                                   (NETHERNET_SCTP_REASSEMBLY_FRAGMENT_LIMIT * nethernet_sctp_reassembly_cost(0));

    return reassembly->fragment_count < 2 * NETHERNET_SCTP_REASSEMBLY_FRAGMENT_LIMIT &&
           reassembly->buffered_bytes + nethernet_sctp_reassembly_cost(size) <=
               association->config.receive_buffer_limit + largest_message;
}

bool nethernet_sctp_association_on_data(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    if (!transfer_receives_data(association)) {
        return true;
    }

    nethernet_sctp_data_chunk data;

    if (nethernet_sctp_data_chunk_parse(&data, chunk) != NETHERNET_STATUS_OK) {
        uint8_t tsn[4] = {0, 0, 0, 0};

        if (chunk->size >= 4) {
            memcpy(tsn, chunk->value, 4);
        }

        nethernet_sctp_association_send_error(association, NETHERNET_SCTP_CAUSE_NO_USER_DATA, tsn, sizeof(tsn));
        nethernet_sctp_association_fail(association, NETHERNET_STATUS_MALFORMED);

        return false;
    }

    nethernet_sctp_receive_tracker *tracker = &association->tracker;
    const nethernet_sctp_tsn_verdict verdict = nethernet_sctp_receive_tracker_classify(tracker, data.tsn);

    if (verdict == NETHERNET_SCTP_TSN_DUPLICATE) {
        association->received.duplicate_chunks++;
        nethernet_sctp_receive_tracker_note_duplicate(tracker, data.tsn);
        association->sack_now = true;

        return true;
    }

    /* The chunk right after the cumulative TSN is taken above the limit too, up to one more message, so that a full
       buffer cannot stall delivery. */
    const bool fills_gap = data.tsn == tracker->cumulative_tsn + 1;

    if (verdict == NETHERNET_SCTP_TSN_OUTSIDE_WINDOW || (!fills_gap && !transfer_has_room(association, data.size))) {
        association->received.refused_chunks++;

        return true;
    }

    if (fills_gap && !transfer_has_room_in_order(association, data.size)) {
        nethernet_sctp_association_fail(association, NETHERNET_STATUS_LIMIT_REACHED);

        return false;
    }

    nethernet_sctp_receive_tracker_record(tracker, data.tsn);
    association->received.data_chunks++;
    association->received.data_bytes += data.size;

    if (data.stream >= association->inbound_streams) {
        const uint8_t cause[4] = {(uint8_t)(data.stream >> 8), (uint8_t)data.stream, 0, 0};
        nethernet_sctp_association_send_error(association, NETHERNET_SCTP_CAUSE_INVALID_STREAM, cause, sizeof(cause));

        return true;
    }

    const nethernet_status status = nethernet_sctp_reassembly_insert(&association->reassembly, &data);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_sctp_association_fail(association, status);

        return false;
    }

    return !association->terminated;
}

static void transfer_notify_writable(nethernet_sctp_association *association)
{
    if (association->blocked && association->outbound.buffered_bytes <= association->config.send_buffer_limit / 2) {
        association->blocked = false;
        association->callbacks.on_writable(association->callbacks.context);
    }
}

static void transfer_apply_sack(nethernet_sctp_association *association, const nethernet_sctp_sack_chunk *sack)
{
    nethernet_sctp_outbound_queue *outbound = &association->outbound;
    const size_t flight_before = outbound->flight_bytes;
    nethernet_sctp_ack_result result;

    if (!nethernet_sctp_outbound_queue_acknowledge(outbound, sack, association->now_ms, &result)) {
        return;
    }

    if (result.rtt_ms != UINT64_MAX) {
        nethernet_sctp_rto_sample(&association->rto, result.rtt_ms);
    }

    if (result.acked_bytes > 0) {
        association->errors = 0;
    }

    nethernet_sctp_congestion_on_ack(&association->congestion, result.acked_bytes, flight_before,
                                     result.cumulative_advanced, sack->cumulative_tsn);

    if (result.fast_retransmit) {
        nethernet_sctp_congestion_on_fast_retransmit(&association->congestion,
                                                     nethernet_sctp_outbound_queue_highest_sent(outbound));
    }

    association->peer_window =
        sack->receive_window > outbound->flight_bytes ? sack->receive_window - outbound->flight_bytes : 0;

    if (!nethernet_sctp_outbound_queue_has_outstanding(outbound)) {
        association->t3_deadline = NETHERNET_NO_DEADLINE;
    } else if (result.cumulative_advanced) {
        association->t3_deadline = association->now_ms + association->rto.timeout;
    }

    transfer_notify_writable(association);
}

void nethernet_sctp_association_on_sack(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    nethernet_sctp_sack_chunk sack;

    if (transfer_acknowledges(association) && nethernet_sctp_sack_chunk_parse(&sack, chunk) == NETHERNET_STATUS_OK) {
        transfer_apply_sack(association, &sack);
    }
}

void nethernet_sctp_association_acknowledge_cumulative(nethernet_sctp_association *association,
                                                       const uint32_t cumulative_tsn)
{
    const nethernet_sctp_sack_chunk sack = {
        .cumulative_tsn = cumulative_tsn,
        .receive_window = (uint32_t)(association->peer_window + association->outbound.flight_bytes),
    };
    transfer_apply_sack(association, &sack);
}

bool nethernet_sctp_association_on_forward_tsn(nethernet_sctp_association *association,
                                               const nethernet_sctp_chunk *chunk)
{
    nethernet_sctp_forward_tsn_chunk forward;

    if (!transfer_receives_data(association) ||
        nethernet_sctp_forward_tsn_chunk_parse(&forward, chunk) != NETHERNET_STATUS_OK) {
        return true;
    }

    nethernet_sctp_receive_tracker_forward(&association->tracker, forward.new_cumulative_tsn);
    association->sack_now = true;
    const nethernet_status status = nethernet_sctp_reassembly_skip(&association->reassembly, &forward);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_sctp_association_fail(association, status);

        return false;
    }

    return !association->terminated;
}

void nethernet_sctp_association_after_packet(nethernet_sctp_association *association, const bool data_received)
{
    if (data_received && transfer_receives_data(association)) {
        ++association->unacked_packets;

        if (nethernet_sctp_receive_tracker_has_gaps(&association->tracker) ||
            association->tracker.duplicate_count > 0 || association->unacked_packets >= 2 ||
            association->state != NETHERNET_SCTP_STATE_ESTABLISHED) {
            association->sack_now = true;
        } else if (association->sack_deadline == NETHERNET_NO_DEADLINE) {
            association->sack_deadline = association->now_ms + NETHERNET_SCTP_DELAYED_SACK_MS;
        }
    }

    nethernet_sctp_association_flush(association);

    if (!association->terminated) {
        nethernet_sctp_association_progress_shutdown(association, data_received);
    }
}

static void transfer_write_sack(nethernet_sctp_association *association, nethernet_sctp_packet_writer *writer)
{
    nethernet_sctp_sack_chunk sack;
    const size_t buffered = association->reassembly.buffered_bytes;
    const size_t limit = association->config.receive_buffer_limit;
    nethernet_sctp_receive_tracker_fill_sack(&association->tracker, &sack);
    sack.receive_window = (uint32_t)(buffered < limit ? limit - buffered : 0);

    /* Keep the SACK small enough to leave room for data in the same packet. */
    if (sack.gap_count > 16) {
        sack.gap_count = 16;
    }

    nethernet_sctp_sack_chunk_write(writer, &sack);
    association->sack_now = false;
    association->unacked_packets = 0;
    association->sack_deadline = NETHERNET_NO_DEADLINE;
}

static void transfer_write_forward_tsn(nethernet_sctp_association *association, nethernet_sctp_packet_writer *writer)
{
    nethernet_sctp_forward_tsn_chunk forward;

    if (!nethernet_sctp_outbound_queue_forward_tsn(&association->outbound, &forward)) {
        return;
    }

    const size_t size = NETHERNET_SCTP_CHUNK_HEADER_SIZE + 4 + (4 * forward.stream_count);

    if (size > nethernet_sctp_packet_writer_room(writer)) {
        nethernet_sctp_association_emit(association, writer);
        nethernet_sctp_packet_writer_begin(writer, writer->bytes.data, association->peer_tag);
    }

    nethernet_sctp_forward_tsn_chunk_write(writer, &forward);

    if (association->t3_deadline == NETHERNET_NO_DEADLINE) {
        association->t3_deadline = association->now_ms + association->rto.timeout;
    }
}

static nethernet_sctp_outbound_chunk *transfer_next_chunk(nethernet_sctp_association *association)
{
    nethernet_sctp_outbound_queue *outbound = &association->outbound;

    if (outbound->flight_bytes >= association->congestion.window) {
        return NULL;
    }

    nethernet_sctp_outbound_chunk *chunk = nethernet_sctp_outbound_queue_next_retransmission(outbound);

    if (chunk != NULL) {
        return chunk;
    }

    chunk = nethernet_sctp_outbound_queue_next_pending(outbound);

    if (chunk == NULL || (outbound->flight_bytes > 0 && association->peer_window < chunk->size)) {
        return NULL;
    }

    return chunk;
}

static void transfer_write_data(nethernet_sctp_association *association, nethernet_sctp_packet_writer *writer)
{
    nethernet_sctp_outbound_chunk *chunk;
    nethernet_sctp_outbound_queue_expire(&association->outbound, association->now_ms);

    while ((chunk = transfer_next_chunk(association)) != NULL) {
        if (NETHERNET_SCTP_DATA_HEADER_SIZE + chunk->size > nethernet_sctp_packet_writer_room(writer)) {
            nethernet_sctp_association_emit(association, writer);
            nethernet_sctp_packet_writer_begin(writer, writer->bytes.data, association->peer_tag);
        }

        nethernet_sctp_data_chunk data = {
            .flags = chunk->flags,
            .tsn = chunk->tsn,
            .stream = chunk->stream,
            .ssn = chunk->ssn,
            .ppid = chunk->ppid,
            .data = chunk->data,
            .size = chunk->size,
        };
        nethernet_sctp_data_chunk_write(writer, &data);

        if (chunk->transmissions == 0) {
            association->peer_window =
                association->peer_window > chunk->size ? association->peer_window - chunk->size : 0;
        }

        nethernet_sctp_outbound_queue_mark_sent(&association->outbound, chunk, association->now_ms);

        if (association->t3_deadline == NETHERNET_NO_DEADLINE) {
            association->t3_deadline = association->now_ms + association->rto.timeout;
        }
    }
}

void nethernet_sctp_association_flush(nethernet_sctp_association *association)
{
    if (!association->peer_known || association->state < NETHERNET_SCTP_STATE_ESTABLISHED) {
        return;
    }

    uint8_t packet[NETHERNET_SCTP_PACKET_LIMIT];
    nethernet_sctp_packet_writer writer;
    nethernet_sctp_packet_writer_begin(&writer, packet, association->peer_tag);

    if (association->sack_now) {
        transfer_write_sack(association, &writer);
    }

    if (transfer_sends_data(association)) {
        if (association->peer_forward_tsn) {
            transfer_write_forward_tsn(association, &writer);
        }

        nethernet_sctp_association_write_reconfig(association, &writer);
        transfer_write_data(association, &writer);
    }

    if (nethernet_sctp_packet_writer_has_chunks(&writer)) {
        nethernet_sctp_association_emit(association, &writer);
    }
}

void nethernet_sctp_association_t3_expired(nethernet_sctp_association *association)
{
    association->t3_deadline = NETHERNET_NO_DEADLINE;

    if (!nethernet_sctp_outbound_queue_has_outstanding(&association->outbound)) {
        return;
    }

    if (++association->errors > NETHERNET_SCTP_ASSOCIATION_RETRANSMISSIONS) {
        nethernet_sctp_association_fail(association, NETHERNET_STATUS_TIMED_OUT);

        return;
    }

    nethernet_sctp_congestion_on_timeout(&association->congestion);
    nethernet_sctp_rto_back_off(&association->rto);
    nethernet_sctp_outbound_queue_retransmit_all(&association->outbound);
    nethernet_sctp_association_flush(association);

    if (association->t3_deadline == NETHERNET_NO_DEADLINE &&
        nethernet_sctp_outbound_queue_has_outstanding(&association->outbound)) {
        association->t3_deadline = association->now_ms + association->rto.timeout;
    }
}
