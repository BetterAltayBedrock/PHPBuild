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
 * @file sctp_association_heartbeat.c
 * @brief SCTP association heartbeats: liveness probing of an idle association and RTT measurement.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/encoding/byte_reader.h"
#include "core/encoding/byte_writer.h"
#include "transport/sctp/sctp_association_record.h"
#include "transport/sctp/sctp_constants.h"

enum { heartbeat_info_size = 12 };

void nethernet_sctp_association_on_heartbeat(nethernet_sctp_association *association, const nethernet_sctp_chunk *chunk)
{
    if (association->state >= NETHERNET_SCTP_STATE_ESTABLISHED && nethernet_sctp_association_may_reply(association)) {
        nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_HEARTBEAT_ACK, 0,
                                              chunk->value, chunk->size);
    }
}

void nethernet_sctp_association_on_heartbeat_ack(nethernet_sctp_association *association,
                                                 const nethernet_sctp_chunk *chunk)
{
    if (chunk->size != heartbeat_info_size || !association->heartbeat_outstanding) {
        return;
    }

    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, chunk->value, chunk->size);
    const uint16_t type = nethernet_byte_reader_u16be(&reader);
    const uint16_t length = nethernet_byte_reader_u16be(&reader);
    const uint64_t sent_ms = nethernet_byte_reader_u64be(&reader);

    if (type != NETHERNET_SCTP_PARAMETER_HEARTBEAT_INFO || length != heartbeat_info_size ||
        sent_ms > association->now_ms) {
        return;
    }

    association->heartbeat_outstanding = false;
    association->errors = 0;
    nethernet_sctp_rto_sample(&association->rto, association->now_ms - sent_ms);
}

void nethernet_sctp_association_heartbeat_expired(nethernet_sctp_association *association)
{
    if (association->state != NETHERNET_SCTP_STATE_ESTABLISHED) {
        association->heartbeat_deadline = NETHERNET_NO_DEADLINE;

        return;
    }

    association->heartbeat_deadline = association->now_ms + NETHERNET_SCTP_HEARTBEAT_INTERVAL_MS +
                                      association->rto.timeout;

    /* Data in flight already proves liveness through its own retransmission timer. */
    if (nethernet_sctp_outbound_queue_has_outstanding(&association->outbound)) {
        association->heartbeat_outstanding = false;

        return;
    }

    if (association->heartbeat_outstanding) {
        ++association->errors;
    }

    if (association->heartbeat_outstanding && association->errors > NETHERNET_SCTP_ASSOCIATION_RETRANSMISSIONS) {
        nethernet_sctp_association_fail(association, NETHERNET_STATUS_TIMED_OUT);

        return;
    }

    uint8_t info[heartbeat_info_size];
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, info, sizeof(info));
    nethernet_byte_writer_u16be(&writer, NETHERNET_SCTP_PARAMETER_HEARTBEAT_INFO);
    nethernet_byte_writer_u16be(&writer, heartbeat_info_size);
    nethernet_byte_writer_u64be(&writer, association->now_ms);
    nethernet_sctp_association_send_chunk(association, association->peer_tag, NETHERNET_SCTP_CHUNK_HEARTBEAT, 0, info,
                                          sizeof(info));
    association->heartbeat_outstanding = true;
}
