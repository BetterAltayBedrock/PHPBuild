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
 * @file sctp_association.c
 * @brief SCTP association: lifetime, packet dispatch, timers and the user operations.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "transport/sctp/sctp_association_record.h"

#include "core/memory/allocation.h"
#include "security/crypto/random.h"
#include "transport/sctp/sctp_constants.h"

static void association_deliver(void *context, const uint16_t stream, const uint32_t ppid, const uint8_t *data,
                                const size_t size)
{
    const nethernet_sctp_association *association = context;
    association->callbacks.on_message(association->callbacks.context, stream, ppid, data, size);
}

static bool association_config_valid(const nethernet_sctp_config *config)
{
    return config->send_buffer_limit > 0 && config->receive_buffer_limit > 0 && config->max_message_size > 0 &&
           config->max_incoming_size > 0 && config->receive_buffer_limit <= UINT32_MAX;
}

static bool association_callbacks_valid(const nethernet_sctp_association_callbacks *callbacks)
{
    return callbacks->send != NULL && callbacks->on_message != NULL && callbacks->on_state != NULL &&
           callbacks->on_stream_reset != NULL && callbacks->on_writable != NULL;
}

nethernet_status nethernet_sctp_association_create(const nethernet_allocator *allocator,
                                                   const nethernet_hmac_key *cookie_key,
                                                   const nethernet_sctp_config *config,
                                                   const nethernet_sctp_association_callbacks *callbacks,
                                                   nethernet_sctp_association **out_association)
{
    if (out_association == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_association = NULL;

    if (!nethernet_allocator_is_valid(allocator) || cookie_key == NULL || config == NULL || callbacks == NULL ||
        !association_config_valid(config) || !association_callbacks_valid(callbacks)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    uint32_t values[2] = {0, 0};

    while (values[0] == 0) {
        if (nethernet_random_fill(values, sizeof(values)) != NETHERNET_STATUS_OK) {
            return NETHERNET_STATUS_CRYPTO_FAILURE;
        }
    }

    nethernet_sctp_association *association =
        nethernet_allocate_zeroed(allocator, sizeof(*association), _Alignof(nethernet_sctp_association));

    if (association == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    association->allocator = allocator;
    association->cookie_key = cookie_key;
    association->config = *config;
    association->callbacks = *callbacks;
    association->local_tag = values[0];
    association->local_tsn = values[1];
    association->t1_deadline = NETHERNET_NO_DEADLINE;
    association->t2_deadline = NETHERNET_NO_DEADLINE;
    association->t3_deadline = NETHERNET_NO_DEADLINE;
    association->sack_deadline = NETHERNET_NO_DEADLINE;
    association->heartbeat_deadline = NETHERNET_NO_DEADLINE;
    association->reconfig.deadline = NETHERNET_NO_DEADLINE;
    association->reconfig.next_request = values[1];
    nethernet_sctp_outbound_queue_init(&association->outbound, allocator, values[1], config->send_buffer_limit);
    nethernet_sctp_receive_tracker_init(&association->tracker, 0);
    nethernet_sctp_reassembly_init(&association->reassembly, allocator, association_deliver, association);
    nethernet_sctp_rto_init(&association->rto);
    *out_association = association;

    return NETHERNET_STATUS_OK;
}

static void association_release_cookie(nethernet_sctp_association *association)
{
    if (association->echo_cookie != NULL) {
        nethernet_release(association->allocator, association->echo_cookie, association->echo_cookie_size);
        association->echo_cookie = NULL;
        association->echo_cookie_size = 0;
    }
}

void nethernet_sctp_association_destroy(nethernet_sctp_association *association)
{
    if (association == NULL) {
        return;
    }

    association_release_cookie(association);
    nethernet_sctp_outbound_queue_release(&association->outbound);
    nethernet_sctp_reassembly_release(&association->reassembly);
    nethernet_release(association->allocator, association, sizeof(*association));
}

void nethernet_sctp_association_emit(nethernet_sctp_association *association, nethernet_sctp_packet_writer *writer)
{
    const size_t size = nethernet_sctp_packet_writer_finish(writer);

    if (size > 0) {
        association->callbacks.send(association->callbacks.context, writer->bytes.data, size);
    }
}

void nethernet_sctp_association_send_chunk(nethernet_sctp_association *association, const uint32_t tag,
                                           const uint8_t type, const uint8_t flags, const void *value,
                                           const size_t size)
{
    uint8_t packet[NETHERNET_SCTP_PACKET_LIMIT];
    nethernet_sctp_packet_writer writer;
    nethernet_sctp_packet_writer_begin(&writer, packet, tag);
    nethernet_sctp_packet_writer_begin_chunk(&writer, type, flags);

    if (size > 0) {
        nethernet_byte_writer_bytes(&writer.bytes, value, size);
    }

    nethernet_sctp_packet_writer_end_chunk(&writer);
    nethernet_sctp_association_emit(association, &writer);
}

bool nethernet_sctp_association_may_reply(nethernet_sctp_association *association)
{
    if (association->packet.replies == NETHERNET_SCTP_REPLIES_PER_PACKET) {
        return false;
    }

    ++association->packet.replies;

    return true;
}

void nethernet_sctp_association_send_error(nethernet_sctp_association *association, const uint16_t cause,
                                           const void *value, size_t size)
{
    enum { cause_room = NETHERNET_SCTP_PACKET_LIMIT - NETHERNET_SCTP_COMMON_HEADER_SIZE -
                        NETHERNET_SCTP_CHUNK_HEADER_SIZE - 8 };

    if (!nethernet_sctp_association_may_reply(association)) {
        return;
    }

    uint8_t body[NETHERNET_SCTP_PACKET_LIMIT];
    size = size > cause_room ? cause_room : size;
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, body, sizeof(body));
    nethernet_byte_writer_u16be(&writer, cause);
    nethernet_byte_writer_u16be(&writer, (uint16_t)(4 + size));
    nethernet_byte_writer_bytes(&writer, value, size);
    nethernet_byte_writer_fill(&writer, 0, (4u - (size % 4u)) % 4u);
    nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_ERROR, 0, body,
                                          nethernet_byte_writer_size(&writer));
}

static void association_stop_timers(nethernet_sctp_association *association)
{
    association->t1_deadline = NETHERNET_NO_DEADLINE;
    association->t2_deadline = NETHERNET_NO_DEADLINE;
    association->t3_deadline = NETHERNET_NO_DEADLINE;
    association->sack_deadline = NETHERNET_NO_DEADLINE;
    association->heartbeat_deadline = NETHERNET_NO_DEADLINE;
    association->reconfig.deadline = NETHERNET_NO_DEADLINE;
}

void nethernet_sctp_association_finish(nethernet_sctp_association *association, const nethernet_status reason)
{
    association->state = NETHERNET_SCTP_STATE_CLOSED;
    association->terminated = true;
    association_stop_timers(association);
    association_release_cookie(association);
    association->callbacks.on_state(association->callbacks.context, NETHERNET_SCTP_STATE_CLOSED, reason);
}

void nethernet_sctp_association_fail(nethernet_sctp_association *association, const nethernet_status reason)
{
    if (association->peer_known) {
        nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_ABORT, 0, NULL,
                                              0);
    }

    nethernet_sctp_association_finish(association, reason);
}

void nethernet_sctp_association_start(nethernet_sctp_association *association, const uint64_t now_ms)
{
    association->now_ms = now_ms;

    if (association->terminated || association->state != NETHERNET_SCTP_STATE_CLOSED || !association->config.initiate) {
        return;
    }

    association->state = NETHERNET_SCTP_STATE_COOKIE_WAIT;
    association->t1_attempts = 0;
    association->t1_deadline = now_ms + association->rto.timeout;
    nethernet_sctp_association_send_init(association);
}

static bool association_tag_accepted(const nethernet_sctp_association *association, const uint32_t tag,
                                     const nethernet_sctp_chunk *chunk)
{
    const bool reflected =
        (chunk->type == NETHERNET_SCTP_CHUNK_ABORT || chunk->type == NETHERNET_SCTP_CHUNK_SHUTDOWN_COMPLETE) &&
        (chunk->flags & NETHERNET_SCTP_ABORT_FLAG_T) != 0;

    if (reflected) {
        return association->peer_known && tag == association->peer_tag;
    }

    return tag == association->local_tag;
}

/* Reports an unknown chunk when its type asks for it and tells whether the rest of the packet is processed. */
static bool association_on_unknown(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    uint8_t copy[NETHERNET_SCTP_PACKET_LIMIT];
    const size_t length = NETHERNET_SCTP_CHUNK_HEADER_SIZE + chunk->size;

    /* A received chunk can be larger than any packet sent; one larger than a sent packet goes unreported. */
    if ((chunk->type & NETHERNET_SCTP_CHUNK_UNKNOWN_REPORT) != 0 && association->peer_known && length <= sizeof(copy)) {
        copy[0] = chunk->type;
        copy[1] = chunk->flags;
        copy[2] = (uint8_t)(length >> 8);
        copy[3] = (uint8_t)length;
        memcpy(copy + NETHERNET_SCTP_CHUNK_HEADER_SIZE, chunk->value, chunk->size);
        nethernet_sctp_association_send_error(association, NETHERNET_SCTP_CAUSE_UNRECOGNIZED_CHUNK, copy, length);
    }

    return (chunk->type & NETHERNET_SCTP_CHUNK_UNKNOWN_SKIP) != 0;
}

static bool association_dispatch(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk,
                                 bool *data_received)
{
    switch (chunk->type) {
    case NETHERNET_SCTP_CHUNK_DATA:
        *data_received = true;

        return nethernet_sctp_association_on_data(association, chunk);
    case NETHERNET_SCTP_CHUNK_SACK:
        if (!association->packet.sack) {
            association->packet.sack = true;
            nethernet_sctp_association_on_sack(association, chunk);
        }

        return true;
    case NETHERNET_SCTP_CHUNK_INIT_ACK:
        nethernet_sctp_association_on_init_ack(association, chunk);

        return true;
    case NETHERNET_SCTP_CHUNK_COOKIE_ECHO:
        nethernet_sctp_association_on_cookie_echo(association, chunk);

        return true;
    case NETHERNET_SCTP_CHUNK_COOKIE_ACK:
        nethernet_sctp_association_on_cookie_ack(association);

        return true;
    case NETHERNET_SCTP_CHUNK_FORWARD_TSN:
        if (association->packet.forward_tsn) {
            return true;
        }

        association->packet.forward_tsn = true;

        return nethernet_sctp_association_on_forward_tsn(association, chunk);
    case NETHERNET_SCTP_CHUNK_RECONFIG:
        nethernet_sctp_association_on_reconfig(association, chunk);

        return true;
    case NETHERNET_SCTP_CHUNK_HEARTBEAT:
        nethernet_sctp_association_on_heartbeat(association, chunk);

        return true;
    case NETHERNET_SCTP_CHUNK_HEARTBEAT_ACK:
        nethernet_sctp_association_on_heartbeat_ack(association, chunk);

        return true;
    case NETHERNET_SCTP_CHUNK_ABORT:
        nethernet_sctp_association_on_abort(association);

        return false;
    case NETHERNET_SCTP_CHUNK_SHUTDOWN:
        nethernet_sctp_association_on_shutdown(association, chunk);

        return true;
    case NETHERNET_SCTP_CHUNK_SHUTDOWN_ACK:
        nethernet_sctp_association_on_shutdown_ack(association);

        return true;
    case NETHERNET_SCTP_CHUNK_SHUTDOWN_COMPLETE:
        nethernet_sctp_association_on_shutdown_complete(association);

        return true;
    case NETHERNET_SCTP_CHUNK_ERROR:
        return true;
    case NETHERNET_SCTP_CHUNK_INIT:
        return false;
    default:
        return association_on_unknown(association, chunk);
    }
}

void nethernet_sctp_association_receive(nethernet_sctp_association *association, const uint8_t *data, const size_t size,
                                        const uint64_t now_ms)
{
    association->now_ms = now_ms;
    association->received.packets++;
    association->packet = (nethernet_sctp_packet_effects){0};
    nethernet_sctp_packet_reader reader;
    nethernet_sctp_chunk chunk;

    if (nethernet_sctp_packet_reader_open(&reader, data, size) != NETHERNET_STATUS_OK ||
        nethernet_sctp_packet_reader_next(&reader, &chunk) != NETHERNET_STATUS_OK) {
        return;
    }

    /* A peer that missed the final SHUTDOWN COMPLETE keeps asking; answer it after the close (RFC 9260 8.4). */
    if (association->terminated) {
        if (chunk.type == NETHERNET_SCTP_CHUNK_SHUTDOWN_ACK && association->peer_known &&
            reader.verification_tag == association->local_tag) {
            nethernet_sctp_association_send_chunk(association, association->local_tag,
                                                  NETHERNET_SCTP_CHUNK_SHUTDOWN_COMPLETE, NETHERNET_SCTP_ABORT_FLAG_T,
                                                  NULL, 0);
        }

        return;
    }

    if (chunk.type == NETHERNET_SCTP_CHUNK_INIT) {
        if (reader.verification_tag == 0 && reader.offset == reader.size) {
            nethernet_sctp_association_on_init(association, &chunk);
        }

        return;
    }

    if (!association_tag_accepted(association, reader.verification_tag, &chunk)) {
        return;
    }

    bool data_received = false;
    bool proceed = true;

    while (proceed) {
        proceed = association_dispatch(association, &chunk, &data_received) && !association->terminated &&
                  nethernet_sctp_packet_reader_next(&reader, &chunk) == NETHERNET_STATUS_OK;
    }

    if (!association->terminated && association->peer_known) {
        nethernet_sctp_association_after_packet(association, data_received);
    }
}

static uint64_t association_earliest(const nethernet_sctp_association *association)
{
    const uint64_t deadlines[] = {
        association->t1_deadline,   association->t2_deadline,        association->t3_deadline,
        association->sack_deadline, association->heartbeat_deadline, association->reconfig.deadline,
    };
    uint64_t earliest = NETHERNET_NO_DEADLINE;

    for (size_t index = 0; index < sizeof(deadlines) / sizeof(deadlines[0]); ++index) {
        earliest = deadlines[index] < earliest ? deadlines[index] : earliest;
    }

    return earliest;
}

uint64_t nethernet_sctp_association_poll(nethernet_sctp_association *association, const uint64_t now_ms)
{
    association->now_ms = now_ms;

    if (!association->terminated && association->t1_deadline <= now_ms) {
        nethernet_sctp_association_t1_expired(association);
    }

    if (!association->terminated && association->t3_deadline <= now_ms) {
        nethernet_sctp_association_t3_expired(association);
    }

    if (!association->terminated && association->sack_deadline <= now_ms) {
        association->sack_deadline = NETHERNET_NO_DEADLINE;
        association->sack_now = true;
        nethernet_sctp_association_flush(association);
    }

    if (!association->terminated && association->t2_deadline <= now_ms) {
        nethernet_sctp_association_t2_expired(association);
    }

    if (!association->terminated && association->heartbeat_deadline <= now_ms) {
        nethernet_sctp_association_heartbeat_expired(association);
    }

    if (!association->terminated && association->reconfig.deadline <= now_ms) {
        nethernet_sctp_association_reconfig_expired(association);
    }

    return association_earliest(association);
}

nethernet_status nethernet_sctp_association_send_parts(nethernet_sctp_association *association, const uint16_t stream,
                                                       const uint32_t ppid, const nethernet_sctp_payload_part *parts,
                                                       const size_t part_count,
                                                       const nethernet_sctp_send_options *options,
                                                       const uint64_t now_ms)
{
    if (association->terminated || association->state > NETHERNET_SCTP_STATE_ESTABLISHED) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    size_t size = 0;

    for (size_t index = 0; parts != NULL && index < part_count; ++index) {
        if (parts[index].data == NULL && parts[index].size > 0) {
            return NETHERNET_STATUS_INVALID_ARGUMENT;
        }

        size += parts[index].size;
    }

    if (size == 0 || options == NULL ||
        (association->state == NETHERNET_SCTP_STATE_ESTABLISHED && stream >= association->outbound_streams)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (size > association->config.max_message_size) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    association->now_ms = now_ms;
    const nethernet_sctp_outbound_message message = {
        .stream = stream,
        .ppid = ppid,
        .unordered = options->unordered,
        .max_retransmissions = options->max_retransmissions,
        .expires_ms = options->lifetime_ms != 0 ? now_ms + options->lifetime_ms : NETHERNET_SCTP_NO_EXPIRY,
        .parts = parts,
        .part_count = part_count,
        .size = size,
    };
    const nethernet_status status =
        nethernet_sctp_outbound_queue_enqueue(&association->outbound, &message, NETHERNET_SCTP_FRAGMENT_LIMIT);

    if (status == NETHERNET_STATUS_WOULD_BLOCK) {
        association->blocked = true;
    }

    if (status == NETHERNET_STATUS_OK && association->state == NETHERNET_SCTP_STATE_ESTABLISHED) {
        nethernet_sctp_association_flush(association);
    }

    return status;
}

nethernet_status nethernet_sctp_association_send(nethernet_sctp_association *association, const uint16_t stream,
                                                 const uint32_t ppid, const void *data, const size_t size,
                                                 const nethernet_sctp_send_options *options, const uint64_t now_ms)
{
    const nethernet_sctp_payload_part part = {.data = data, .size = size};

    return nethernet_sctp_association_send_parts(association, stream, ppid, &part, 1, options, now_ms);
}

void nethernet_sctp_association_wait_for_room(nethernet_sctp_association *association)
{
    association->blocked = true;
}

size_t nethernet_sctp_association_send_room(const nethernet_sctp_association *association)
{
    return association->config.send_buffer_limit - association->outbound.buffered_bytes;
}

uint64_t nethernet_sctp_association_round_trip_ms(const nethernet_sctp_association *association)
{
    return association->rto.measured ? association->rto.smoothed : 0;
}

void nethernet_sctp_association_shutdown(nethernet_sctp_association *association, const uint64_t now_ms)
{
    association->now_ms = now_ms;

    if (association->terminated) {
        return;
    }

    if (association->state < NETHERNET_SCTP_STATE_ESTABLISHED) {
        nethernet_sctp_association_fail(association, NETHERNET_STATUS_OK);

        return;
    }

    if (association->state == NETHERNET_SCTP_STATE_ESTABLISHED) {
        association->state = NETHERNET_SCTP_STATE_SHUTDOWN_PENDING;
        nethernet_sctp_association_progress_shutdown(association, false);
    }
}

void nethernet_sctp_association_abort(nethernet_sctp_association *association)
{
    if (association->terminated) {
        return;
    }

    if (association->peer_known) {
        nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_ABORT, 0, NULL,
                                              0);
    }

    association->state = NETHERNET_SCTP_STATE_CLOSED;
    association->terminated = true;
    association_stop_timers(association);
    association_release_cookie(association);
}

nethernet_sctp_state nethernet_sctp_association_state(const nethernet_sctp_association *association)
{
    return association->state;
}

size_t nethernet_sctp_association_buffered_bytes(const nethernet_sctp_association *association)
{
    return association->outbound.buffered_bytes;
}

void nethernet_sctp_association_read_receive_counters(const nethernet_sctp_association *association,
                                                      nethernet_sctp_receive_counters *out)
{
    *out = association->received;
    out->reassembly_bytes = association->reassembly.buffered_bytes;
}
