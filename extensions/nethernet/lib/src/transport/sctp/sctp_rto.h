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
 * @file sctp_rto.h
 * @brief Retransmission timeout estimator (RFC 9260 section 6.3.1).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_RTO_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_RTO_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Estimator state; times in milliseconds. */
typedef struct nethernet_sctp_rto {
    uint64_t smoothed;  /**< Smoothed round trip time. */
    uint64_t variation; /**< Round trip time variation. */
    uint64_t timeout;   /**< Current retransmission timeout. */
    bool measured;      /**< A sample was taken. */
} nethernet_sctp_rto;

/** @brief Starts at NETHERNET_SCTP_RTO_INITIAL_MS. */
void nethernet_sctp_rto_init(nethernet_sctp_rto *rto);

/**
 * @brief Adds a round trip sample from a chunk sent only once.
 *
 * @param rto     Estimator.
 * @param rtt_ms  Measured round trip time.
 */
void nethernet_sctp_rto_sample(nethernet_sctp_rto *rto, uint64_t rtt_ms);

/** @brief Doubles the timeout after an expiry, up to NETHERNET_SCTP_RTO_MAX_MS. */
void nethernet_sctp_rto_back_off(nethernet_sctp_rto *rto);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_RTO_H */
