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
 * @file sctp_forward_tsn_chunk.h
 * @brief FORWARD TSN chunk codec (RFC 3758 section 3.2).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_FORWARD_TSN_CHUNK_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_FORWARD_TSN_CHUNK_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_packet_reader.h"
#include "transport/sctp/sctp_packet_writer.h"

/** @brief Entries that fit one packet; decoding never truncates. */
#define NETHERNET_SCTP_FORWARD_TSN_STREAM_LIMIT                                                                        \
    ((NETHERNET_SCTP_PACKET_LIMIT - NETHERNET_SCTP_COMMON_HEADER_SIZE - 8u) / 4u)

/** @brief Ordered stream whose messages up to @c ssn were skipped. */
typedef struct nethernet_sctp_skipped_stream {
    uint16_t stream; /**< Stream identifier. */
    uint16_t ssn;    /**< Largest skipped stream sequence number. */
} nethernet_sctp_skipped_stream;

/** @brief Decoded FORWARD TSN. */
typedef struct nethernet_sctp_forward_tsn_chunk {
    uint32_t new_cumulative_tsn; /**< The receiver treats every TSN up to this one as received. */
    size_t stream_count;         /**< Entries used in @c streams. */
    nethernet_sctp_skipped_stream streams[NETHERNET_SCTP_FORWARD_TSN_STREAM_LIMIT]; /**< Ordered streams affected. */
} nethernet_sctp_forward_tsn_chunk;

/**
 * @brief Decodes a FORWARD TSN.
 *
 * @param out   Receives the fields.
 * @param chunk Chunk of type NETHERNET_SCTP_CHUNK_FORWARD_TSN.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_sctp_forward_tsn_chunk_parse(nethernet_sctp_forward_tsn_chunk *out,
                                                        const nethernet_sctp_chunk *chunk);

/**
 * @brief Appends a FORWARD TSN.
 *
 * @param writer  Packet writer.
 * @param forward Fields to write.
 */
void nethernet_sctp_forward_tsn_chunk_write(nethernet_sctp_packet_writer *writer,
                                            const nethernet_sctp_forward_tsn_chunk *forward);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_FORWARD_TSN_CHUNK_H */
