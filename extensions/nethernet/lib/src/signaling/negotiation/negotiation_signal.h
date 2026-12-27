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
 * @file negotiation_signal.h
 * @brief NetherNet negotiation signals exchanged by every signaling form: "<TYPE> <connection id> <data>".
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_NEGOTIATION_NEGOTIATION_SIGNAL_H
#define NETHERNET_SIGNALING_NEGOTIATION_NEGOTIATION_SIGNAL_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

/** @brief Signal type. */
typedef enum nethernet_negotiation_kind {
    NETHERNET_NEGOTIATION_CONNECT_REQUEST = 0, /**< "CONNECTREQUEST": SDP offer. */
    NETHERNET_NEGOTIATION_CONNECT_RESPONSE,    /**< "CONNECTRESPONSE": SDP answer. */
    NETHERNET_NEGOTIATION_CANDIDATE_ADD,       /**< "CANDIDATEADD": one ICE candidate line. */
    NETHERNET_NEGOTIATION_CONNECT_ERROR,       /**< "CONNECTERROR": numeric error code. */
    NETHERNET_NEGOTIATION_KIND_COUNT,          /**< Number of signal types. */
} nethernet_negotiation_kind;

/** @brief Decoded signal; the data points into the parsed text. */
typedef struct nethernet_negotiation_signal {
    nethernet_negotiation_kind kind; /**< Signal type. */
    uint64_t connection_id;          /**< Identifier chosen by the side that sent CONNECTREQUEST. */
    const char *data;                /**< Payload; not terminated. */
    size_t data_size;                /**< Payload size. */
} nethernet_negotiation_signal;

/**
 * @brief Returns the keyword of a signal type, as it appears on the wire.
 *
 * @param kind Signal type.
 * @return "CONNECTREQUEST", "CONNECTRESPONSE", "CANDIDATEADD", "CONNECTERROR", or "UNKNOWN" for any other value.
 */
const char *nethernet_negotiation_kind_name(nethernet_negotiation_kind kind);

/**
 * @brief Decodes a signal without copying.
 *
 * @param text Signal text; not necessarily terminated.
 * @param size Text size.
 * @param out  Receives the fields.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_negotiation_signal_parse(const char *text, size_t size, nethernet_negotiation_signal *out);

/**
 * @brief Encodes a signal without a terminator.
 *
 * @param signal   Signal.
 * @param buffer   Destination; may be null to measure.
 * @param capacity Destination size.
 * @param out_size Receives the size needed, also when the destination is too small.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_negotiation_signal_format(const nethernet_negotiation_signal *signal, char *buffer,
                                                     size_t capacity, size_t *out_size);

#endif /* NETHERNET_SIGNALING_NEGOTIATION_NEGOTIATION_SIGNAL_H */
