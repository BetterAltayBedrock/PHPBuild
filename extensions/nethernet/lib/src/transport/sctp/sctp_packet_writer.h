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
 * @file sctp_packet_writer.h
 * @brief Builder of outgoing SCTP packets: common header, chunks and the CRC-32C checksum.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_PACKET_WRITER_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_PACKET_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/encoding/byte_writer.h"

/** @brief Packet under construction in a buffer of NETHERNET_SCTP_PACKET_LIMIT bytes. */
typedef struct nethernet_sctp_packet_writer {
    nethernet_byte_writer bytes; /**< Destination. */
    size_t chunk_start;          /**< Offset of the chunk being written. */
} nethernet_sctp_packet_writer;

/**
 * @brief Starts a packet.
 *
 * @param writer           Writer to initialize.
 * @param buffer           Destination of at least NETHERNET_SCTP_PACKET_LIMIT bytes.
 * @param verification_tag Tag of the receiver.
 */
void nethernet_sctp_packet_writer_begin(nethernet_sctp_packet_writer *writer, uint8_t *buffer,
                                        uint32_t verification_tag);

/** @brief Returns the bytes still free for chunks. */
size_t nethernet_sctp_packet_writer_room(const nethernet_sctp_packet_writer *writer);

/**
 * @brief Starts a chunk; its value is written with the byte writer and closed by end_chunk.
 *
 * @param writer Writer.
 * @param type   Chunk type.
 * @param flags  Chunk flags.
 */
void nethernet_sctp_packet_writer_begin_chunk(nethernet_sctp_packet_writer *writer, uint8_t type, uint8_t flags);

/** @brief Sets the length of the current chunk and pads it to four bytes. */
void nethernet_sctp_packet_writer_end_chunk(nethernet_sctp_packet_writer *writer);

/** @brief Returns true when at least one chunk was written. */
bool nethernet_sctp_packet_writer_has_chunks(const nethernet_sctp_packet_writer *writer);

/**
 * @brief Writes the checksum.
 *
 * @param writer Writer.
 * @return Packet size, or zero when something did not fit.
 */
size_t nethernet_sctp_packet_writer_finish(nethernet_sctp_packet_writer *writer);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_PACKET_WRITER_H */
