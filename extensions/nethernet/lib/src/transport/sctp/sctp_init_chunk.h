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
 * @file sctp_init_chunk.h
 * @brief INIT and INIT ACK chunk codec, including the parameters used by WebRTC data channels.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_INIT_CHUNK_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_INIT_CHUNK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "transport/sctp/sctp_packet_reader.h"
#include "transport/sctp/sctp_packet_writer.h"

/** @brief Most unrecognized parameters reported back in an INIT ACK. */
#define NETHERNET_SCTP_UNRECOGNIZED_PARAMETER_LIMIT 4u

/** @brief Parameter the receiver did not recognize and must report; points into the packet. */
typedef struct nethernet_sctp_unrecognized_parameter {
    const uint8_t *data; /**< Whole parameter, header included. */
    size_t size;         /**< Parameter length without padding. */
} nethernet_sctp_unrecognized_parameter;

/** @brief Decoded INIT or INIT ACK. */
typedef struct nethernet_sctp_init_chunk {
    uint32_t initiate_tag;      /**< Tag the receiver must put in its packets; never zero. */
    uint32_t receive_window;    /**< Advertised receiver window credit. */
    uint16_t outbound_streams;  /**< Streams the sender wants to open. */
    uint16_t inbound_streams;   /**< Streams the sender accepts. */
    uint32_t initial_tsn;       /**< First TSN the sender will use. */
    bool forward_tsn_supported; /**< Partial reliability extension (RFC 3758). */
    bool reconfig_supported;    /**< Stream reconfiguration extension (RFC 6525). */
    const uint8_t *cookie;      /**< State cookie of an INIT ACK, or null. */
    size_t cookie_size;         /**< Cookie size. */
    size_t unrecognized_count;  /**< Entries used in @c unrecognized. */
    nethernet_sctp_unrecognized_parameter unrecognized[NETHERNET_SCTP_UNRECOGNIZED_PARAMETER_LIMIT]; /**< To report. */
} nethernet_sctp_init_chunk;

/**
 * @brief Decodes an INIT or INIT ACK.
 *
 * @param out   Receives the fields.
 * @param chunk Chunk of type NETHERNET_SCTP_CHUNK_INIT or NETHERNET_SCTP_CHUNK_INIT_ACK.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when a mandatory field is missing or zero.
 */
nethernet_status nethernet_sctp_init_chunk_parse(nethernet_sctp_init_chunk *out, const nethernet_sctp_chunk *chunk);

/**
 * @brief Appends an INIT or INIT ACK announcing partial reliability and stream reconfiguration.
 *
 * The cookie and the unrecognized parameters are written when present.
 *
 * @param writer Packet writer.
 * @param type   NETHERNET_SCTP_CHUNK_INIT or NETHERNET_SCTP_CHUNK_INIT_ACK.
 * @param init   Fields to write.
 */
void nethernet_sctp_init_chunk_write(nethernet_sctp_packet_writer *writer, uint8_t type,
                                     const nethernet_sctp_init_chunk *init);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_INIT_CHUNK_H */
