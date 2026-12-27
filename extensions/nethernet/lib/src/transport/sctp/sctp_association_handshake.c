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
 * @file sctp_association_handshake.c
 * @brief SCTP association handshake: INIT, INIT ACK, COOKIE ECHO and COOKIE ACK, including simultaneous INITs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/memory/allocation.h"
#include "transport/sctp/sctp_association_record.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_init_chunk.h"
#include "transport/sctp/sctp_state_cookie.h"

static uint16_t handshake_min(const uint16_t left, const uint16_t right)
{
    return left < right ? left : right;
}

void nethernet_sctp_association_send_init(nethernet_sctp_association *association)
{
    uint8_t packet[NETHERNET_SCTP_PACKET_LIMIT];
    nethernet_sctp_packet_writer writer;
    const nethernet_sctp_init_chunk init = {
        .initiate_tag = association->local_tag,
        .receive_window = (uint32_t)association->config.receive_buffer_limit,
        .outbound_streams = NETHERNET_SCTP_STREAM_COUNT,
        .inbound_streams = NETHERNET_SCTP_STREAM_COUNT,
        .initial_tsn = association->local_tsn,
    };
    nethernet_sctp_packet_writer_begin(&writer, packet, 0);
    nethernet_sctp_init_chunk_write(&writer, NETHERNET_SCTP_CHUNK_INIT, &init);
    nethernet_sctp_association_emit(association, &writer);
}

/* What the peer announced in its INIT or INIT ACK, or what the cookie kept of it. */
typedef struct handshake_peer {
    uint32_t tag;         /* Verification tag of the peer. */
    uint32_t initial_tsn; /* First TSN of the peer. */
    uint32_t window;      /* Receive window of the peer. */
    uint16_t outbound;    /* Streams this side may send on. */
    uint16_t inbound;     /* Streams the peer may send on. */
    bool forward_tsn;     /* The peer supports FORWARD TSN. */
    bool reconfig;        /* The peer supports stream reconfiguration. */
} handshake_peer;

static void handshake_learn_peer(nethernet_sctp_association *association, const handshake_peer *peer)
{
    association->peer_tag = peer->tag;
    association->peer_window = peer->window;
    association->outbound_streams = peer->outbound;
    association->inbound_streams = peer->inbound;
    association->peer_forward_tsn = peer->forward_tsn;
    association->peer_reconfig = peer->reconfig;
    association->reconfig.peer_expected = peer->initial_tsn;
    association->reconfig.peer_last_result = NETHERNET_SCTP_RECONFIG_PERFORMED;
    nethernet_sctp_receive_tracker_init(&association->tracker, peer->initial_tsn);
    association->peer_known = true;
}

static void handshake_establish(nethernet_sctp_association *association)
{
    association->state = NETHERNET_SCTP_STATE_ESTABLISHED;
    association->t1_deadline = NETHERNET_NO_DEADLINE;
    association->errors = 0;
    association->heartbeat_deadline = association->now_ms + NETHERNET_SCTP_HEARTBEAT_INTERVAL_MS +
                                      association->rto.timeout;
    nethernet_sctp_congestion_init(&association->congestion, association->peer_window);
    if (association->echo_cookie != NULL) {
        nethernet_release(association->allocator, association->echo_cookie, association->echo_cookie_size);
        association->echo_cookie = NULL;
        association->echo_cookie_size = 0;
    }

    association->callbacks.on_state(association->callbacks.context, NETHERNET_SCTP_STATE_ESTABLISHED,
                                    NETHERNET_STATUS_OK);

    if (association->state == NETHERNET_SCTP_STATE_ESTABLISHED) {
        nethernet_sctp_association_flush(association);
    }
}

void nethernet_sctp_association_on_init(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    nethernet_sctp_init_chunk init;

    if (nethernet_sctp_init_chunk_parse(&init, chunk) != NETHERNET_STATUS_OK) {
        return;
    }

    const nethernet_sctp_state_cookie cookie = {
        .created_ms = association->now_ms,
        .local_tag = association->local_tag,
        .peer_tag = init.initiate_tag,
        .local_tsn = association->local_tsn,
        .peer_tsn = init.initial_tsn,
        .peer_window = init.receive_window,
        .outbound = handshake_min(NETHERNET_SCTP_STREAM_COUNT, init.inbound_streams),
        .inbound = handshake_min(NETHERNET_SCTP_STREAM_COUNT, init.outbound_streams),
        .peer_forward_tsn = init.forward_tsn_supported,
        .peer_reconfig = init.reconfig_supported,
    };
    uint8_t sealed[NETHERNET_SCTP_COOKIE_SIZE];

    if (nethernet_sctp_state_cookie_seal(association->cookie_key, &cookie, sealed) != NETHERNET_STATUS_OK) {
        return;
    }

    nethernet_sctp_init_chunk reply = {
        .initiate_tag = association->local_tag,
        .receive_window = (uint32_t)association->config.receive_buffer_limit,
        .outbound_streams = NETHERNET_SCTP_STREAM_COUNT,
        .inbound_streams = NETHERNET_SCTP_STREAM_COUNT,
        .initial_tsn = association->local_tsn,
        .cookie = sealed,
        .cookie_size = sizeof(sealed),
        .unrecognized_count = init.unrecognized_count,
    };
    memcpy(reply.unrecognized, init.unrecognized, sizeof(init.unrecognized));
    uint8_t packet[NETHERNET_SCTP_PACKET_LIMIT];
    nethernet_sctp_packet_writer writer;
    nethernet_sctp_packet_writer_begin(&writer, packet, init.initiate_tag);
    nethernet_sctp_init_chunk_write(&writer, NETHERNET_SCTP_CHUNK_INIT_ACK, &reply);
    nethernet_sctp_association_emit(association, &writer);
}

static void handshake_send_cookie_echo(nethernet_sctp_association *association)
{
    nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_COOKIE_ECHO, 0,
                                          association->echo_cookie, association->echo_cookie_size);
}

void nethernet_sctp_association_on_init_ack(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    nethernet_sctp_init_chunk init;

    if (association->state != NETHERNET_SCTP_STATE_COOKIE_WAIT ||
        nethernet_sctp_init_chunk_parse(&init, chunk) != NETHERNET_STATUS_OK || init.cookie == NULL ||
        init.cookie_size == 0) {
        return;
    }

    uint8_t *cookie = nethernet_allocate(association->allocator, init.cookie_size, 1);

    if (cookie == NULL) {
        nethernet_sctp_association_finish(association, NETHERNET_STATUS_OUT_OF_MEMORY);

        return;
    }

    memcpy(cookie, init.cookie, init.cookie_size);
    association->echo_cookie = cookie;
    association->echo_cookie_size = init.cookie_size;
    handshake_learn_peer(association, &(handshake_peer){
                                          .tag = init.initiate_tag,
                                          .initial_tsn = init.initial_tsn,
                                          .window = init.receive_window,
                                          .outbound = handshake_min(NETHERNET_SCTP_STREAM_COUNT, init.inbound_streams),
                                          .inbound = handshake_min(NETHERNET_SCTP_STREAM_COUNT, init.outbound_streams),
                                          .forward_tsn = init.forward_tsn_supported,
                                          .reconfig = init.reconfig_supported,
                                      });
    association->state = NETHERNET_SCTP_STATE_COOKIE_ECHOED;
    association->t1_attempts = 0;
    association->t1_deadline = association->now_ms + association->rto.timeout;
    handshake_send_cookie_echo(association);
}

void nethernet_sctp_association_on_cookie_echo(nethernet_sctp_association *association,
                                               const nethernet_sctp_chunk *chunk)
{
    nethernet_sctp_state_cookie cookie;

    if (nethernet_sctp_state_cookie_open(association->cookie_key, chunk->value, chunk->size, &cookie) !=
        NETHERNET_STATUS_OK || cookie.local_tag != association->local_tag || cookie.created_ms > association->now_ms ||
        association->now_ms - cookie.created_ms > NETHERNET_SCTP_COOKIE_LIFETIME_MS) {
        return;
    }

    if (association->state >= NETHERNET_SCTP_STATE_ESTABLISHED) {
        if (cookie.peer_tag != association->peer_tag) {
            nethernet_sctp_association_fail(association, NETHERNET_STATUS_CONNECTION_RESET);

            return;
        }

        if (nethernet_sctp_association_may_reply(association)) {
            nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_COOKIE_ACK,
                                                  0, NULL, 0);
        }

        return;
    }

    handshake_learn_peer(association, &(handshake_peer){
                                          .tag = cookie.peer_tag,
                                          .initial_tsn = cookie.peer_tsn,
                                          .window = cookie.peer_window,
                                          .outbound = cookie.outbound,
                                          .inbound = cookie.inbound,
                                          .forward_tsn = cookie.peer_forward_tsn,
                                          .reconfig = cookie.peer_reconfig,
                                      });
    nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_COOKIE_ACK, 0, NULL,
                                          0);
    handshake_establish(association);
}

void nethernet_sctp_association_on_cookie_ack(nethernet_sctp_association *association)
{
    if (association->state == NETHERNET_SCTP_STATE_COOKIE_ECHOED) {
        handshake_establish(association);
    }
}

void nethernet_sctp_association_t1_expired(nethernet_sctp_association *association)
{
    if (++association->t1_attempts > NETHERNET_SCTP_INIT_RETRANSMISSIONS) {
        nethernet_sctp_association_finish(association, NETHERNET_STATUS_TIMED_OUT);

        return;
    }

    nethernet_sctp_rto_back_off(&association->rto);
    association->t1_deadline = association->now_ms + association->rto.timeout;

    if (association->state == NETHERNET_SCTP_STATE_COOKIE_WAIT) {
        nethernet_sctp_association_send_init(association);
    } else if (association->state == NETHERNET_SCTP_STATE_COOKIE_ECHOED) {
        handshake_send_cookie_echo(association);
    } else {
        association->t1_deadline = NETHERNET_NO_DEADLINE;
    }
}
