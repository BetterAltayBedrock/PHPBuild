/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file sctp_data_chunk.h
 * @brief DATA chunk codec (RFC 9260 section 3.3.1).
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_DATA_CHUNK_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_DATA_CHUNK_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "transport/sctp/sctp_packet_reader.h"
#include "transport/sctp/sctp_packet_writer.h"

/** @brief Decoded DATA chunk; the payload points into the packet. */
typedef struct nethernet_sctp_data_chunk {
    uint8_t flags;       /**< NETHERNET_SCTP_DATA_FLAG_* bits. */
    uint32_t tsn;        /**< Transmission sequence number. */
    uint16_t stream;     /**< Stream identifier. */
    uint16_t ssn;        /**< Stream sequence number; ignored for unordered chunks. */
    uint32_t ppid;       /**< Payload protocol identifier. */
    const uint8_t *data; /**< User data. */
    size_t size;         /**< User data size; never zero. */
} nethernet_sctp_data_chunk;

/**
 * @brief Decodes a DATA chunk.
 *
 * @param out   Receives the fields.
 * @param chunk Chunk of type NETHERNET_SCTP_CHUNK_DATA.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when the header is short or the chunk has no data.
 */
nethernet_status nethernet_sctp_data_chunk_parse(nethernet_sctp_data_chunk *out, const nethernet_sctp_chunk *chunk);

/**
 * @brief Appends a DATA chunk.
 *
 * @param writer Packet writer with room for NETHERNET_SCTP_DATA_HEADER_SIZE plus the data.
 * @param data   Chunk to write.
 */
void nethernet_sctp_data_chunk_write(nethernet_sctp_packet_writer *writer, const nethernet_sctp_data_chunk *data);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_DATA_CHUNK_H */
