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
 * @file sctp_packet_reader.h
 * @brief Validation of received SCTP packets and iteration over their chunks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_PACKET_READER_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_PACKET_READER_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

/** @brief One chunk inside a packet; the value excludes the chunk header and the padding. */
typedef struct nethernet_sctp_chunk {
    uint8_t type;         /**< Chunk type. */
    uint8_t flags;        /**< Chunk flags. */
    const uint8_t *value; /**< Chunk value. */
    size_t size;          /**< Value size. */
} nethernet_sctp_chunk;

/** @brief Cursor over a validated packet. */
typedef struct nethernet_sctp_packet_reader {
    const uint8_t *data;       /**< Whole packet. */
    size_t size;               /**< Packet size. */
    size_t offset;             /**< Offset of the next chunk. */
    uint16_t source_port;      /**< Sender port. */
    uint16_t destination_port; /**< Receiver port. */
    uint32_t verification_tag; /**< Verification tag of the packet. */
} nethernet_sctp_packet_reader;

/**
 * @brief Checks the common header and the CRC-32C checksum and positions the reader on the first chunk.
 *
 * @param reader Reader to initialize.
 * @param data   Packet bytes; must outlive the reader.
 * @param size   Packet size.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_sctp_packet_reader_open(nethernet_sctp_packet_reader *reader, const uint8_t *data,
                                                   size_t size);

/**
 * @brief Moves to the next chunk.
 *
 * @param reader    Reader.
 * @param out_chunk Receives the chunk.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_CLOSED after the last chunk, or NETHERNET_STATUS_MALFORMED when a
 *         chunk does not fit the packet.
 */
nethernet_status nethernet_sctp_packet_reader_next(nethernet_sctp_packet_reader *reader,
                                                   nethernet_sctp_chunk *out_chunk);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_PACKET_READER_H */
