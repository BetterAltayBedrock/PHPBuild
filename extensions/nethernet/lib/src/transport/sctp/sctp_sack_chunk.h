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
 * @file sctp_sack_chunk.h
 * @brief SACK chunk codec (RFC 9260 section 3.3.4).
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_SACK_CHUNK_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_SACK_CHUNK_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "transport/sctp/sctp_packet_reader.h"
#include "transport/sctp/sctp_packet_writer.h"

#define NETHERNET_SCTP_GAP_BLOCK_LIMIT 64u /**< Gap blocks kept when decoding or written per SACK. */
#define NETHERNET_SCTP_DUPLICATE_LIMIT 16u /**< Duplicate TSNs kept when decoding or written per SACK. */

/** @brief Range of received TSNs as offsets from the cumulative TSN, both inclusive. */
typedef struct nethernet_sctp_gap_block {
    uint16_t start; /**< First offset; at least one. */
    uint16_t end;   /**< Last offset; not below start. */
} nethernet_sctp_gap_block;

/** @brief Decoded SACK. Blocks past NETHERNET_SCTP_GAP_BLOCK_LIMIT are dropped when decoding. */
typedef struct nethernet_sctp_sack_chunk {
    uint32_t cumulative_tsn;                                       /**< Highest TSN received in sequence. */
    uint32_t receive_window;                                       /**< Advertised receiver window credit. */
    size_t gap_count;                                              /**< Entries used in @c gaps. */
    nethernet_sctp_gap_block gaps[NETHERNET_SCTP_GAP_BLOCK_LIMIT]; /**< Ranges received above the cumulative TSN. */
    size_t duplicate_count;                                        /**< Entries used in @c duplicates. */
    uint32_t duplicates[NETHERNET_SCTP_DUPLICATE_LIMIT];           /**< TSNs received more than once. */
} nethernet_sctp_sack_chunk;

/**
 * @brief Decodes a SACK.
 *
 * @param out   Receives the fields.
 * @param chunk Chunk of type NETHERNET_SCTP_CHUNK_SACK.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when the counts do not match the size or a block is
 *         inverted.
 */
nethernet_status nethernet_sctp_sack_chunk_parse(nethernet_sctp_sack_chunk *out, const nethernet_sctp_chunk *chunk);

/**
 * @brief Appends a SACK.
 *
 * @param writer Packet writer.
 * @param sack   Fields to write.
 */
void nethernet_sctp_sack_chunk_write(nethernet_sctp_packet_writer *writer, const nethernet_sctp_sack_chunk *sack);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_SACK_CHUNK_H */
