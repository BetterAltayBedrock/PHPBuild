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
 * @file sctp_reconfig_chunk.h
 * @brief RE-CONFIG chunk codec for stream resets (RFC 6525).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_RECONFIG_CHUNK_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_RECONFIG_CHUNK_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "transport/sctp/sctp_packet_reader.h"
#include "transport/sctp/sctp_packet_writer.h"

#define NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT 2u  /**< Parameters a RE-CONFIG chunk may carry. */
#define NETHERNET_SCTP_RESET_STREAM_LIMIT       64u /**< Streams written in one outgoing reset request. */

/** @brief Result codes of a reconfiguration response. */
typedef enum nethernet_sctp_reconfig_result {
    NETHERNET_SCTP_RECONFIG_NOTHING_TO_DO = 0, /**< Success, nothing to do. */
    NETHERNET_SCTP_RECONFIG_PERFORMED = 1,     /**< Success, performed. */
    NETHERNET_SCTP_RECONFIG_DENIED = 2,        /**< Denied. */
    NETHERNET_SCTP_RECONFIG_WRONG_SSN = 3,     /**< Error, wrong SSN. */
    NETHERNET_SCTP_RECONFIG_BUSY = 4,          /**< Error, request already in progress. */
    NETHERNET_SCTP_RECONFIG_BAD_SEQUENCE = 5,  /**< Error, bad sequence number. */
    NETHERNET_SCTP_RECONFIG_IN_PROGRESS = 6,   /**< In progress. */
} nethernet_sctp_reconfig_result;

/** @brief Kind of a decoded parameter. */
typedef enum nethernet_sctp_reconfig_kind {
    NETHERNET_SCTP_RECONFIG_OUTGOING_RESET = 0,  /**< Outgoing SSN reset request. */
    NETHERNET_SCTP_RECONFIG_RESPONSE,            /**< Reconfiguration response. */
    NETHERNET_SCTP_RECONFIG_UNSUPPORTED_REQUEST, /**< Any other request; answered with
                                                      NETHERNET_SCTP_RECONFIG_DENIED. */
} nethernet_sctp_reconfig_kind;

/** @brief Decoded parameter; the stream list points into the packet as big-endian 16-bit values. */
typedef struct nethernet_sctp_reconfig_parameter {
    nethernet_sctp_reconfig_kind kind; /**< Parameter kind. */
    uint32_t sequence;                 /**< Request sequence number, or the answered one for a response. */
    uint32_t last_tsn;                 /**< Last TSN the sender assigned; outgoing reset only. */
    uint32_t result;                   /**< Result code; response only. */
    const uint8_t *streams;            /**< Streams to reset; empty means all; outgoing reset only. */
    size_t stream_count;               /**< Number of streams. */
} nethernet_sctp_reconfig_parameter;

/** @brief Outgoing SSN reset request to write. */
typedef struct nethernet_sctp_reset_request {
    uint32_t sequence;       /**< Request sequence number. */
    uint32_t last_response;  /**< Sequence number of the last request received from the peer. */
    uint32_t last_tsn;       /**< Last TSN assigned by the sender. */
    const uint16_t *streams; /**< Streams to reset. */
    size_t stream_count;     /**< At most NETHERNET_SCTP_RESET_STREAM_LIMIT. */
} nethernet_sctp_reset_request;

/** @brief Response to write. */
typedef struct nethernet_sctp_reconfig_response {
    uint32_t sequence; /**< Answered request sequence number. */
    uint32_t result;   /**< Result code. */
} nethernet_sctp_reconfig_response;

/**
 * @brief Decodes the parameters of a RE-CONFIG chunk.
 *
 * @param chunk      Chunk of type NETHERNET_SCTP_CHUNK_RECONFIG.
 * @param out        Receives up to NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT parameters.
 * @param out_count  Receives the number of parameters.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when a parameter is truncated, unknown or exceeds the
 * limit.
 */
nethernet_status nethernet_sctp_reconfig_chunk_parse(const nethernet_sctp_chunk *chunk,
                                                     nethernet_sctp_reconfig_parameter out[
    NETHERNET_SCTP_RECONFIG_PARAMETER_LIMIT], size_t *out_count);

/**
 * @brief Appends a RE-CONFIG chunk with a response, a request, or both.
 *
 * @param writer   Packet writer.
 * @param response Response to include, or null.
 * @param request  Request to include, or null.
 */
void nethernet_sctp_reconfig_chunk_write(nethernet_sctp_packet_writer *writer,
                                         const nethernet_sctp_reconfig_response *response,
                                         const nethernet_sctp_reset_request *request);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_RECONFIG_CHUNK_H */
