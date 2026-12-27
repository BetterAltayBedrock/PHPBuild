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
 * @file sctp_congestion.h
 * @brief Congestion window control (RFC 9260 section 7.2) measured in payload bytes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_CONGESTION_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_CONGESTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Controller state. */
typedef struct nethernet_sctp_congestion {
    size_t window;          /**< Congestion window. */
    size_t threshold;       /**< Slow start threshold. */
    size_t partial_bytes;   /**< Bytes acknowledged during congestion avoidance. */
    bool in_fast_recovery;  /**< A fast retransmit is being recovered. */
    uint32_t recovery_exit; /**< TSN whose acknowledgement ends fast recovery. */
} nethernet_sctp_congestion;

/**
 * @brief Starts in slow start.
 *
 * @param congestion  Controller.
 * @param peer_window Receiver window announced by the peer, the initial threshold.
 */
void nethernet_sctp_congestion_init(nethernet_sctp_congestion *congestion, size_t peer_window);

/**
 * @brief Grows the window after a SACK.
 *
 * @param congestion     Controller.
 * @param acked_bytes    Payload newly acknowledged.
 * @param flight_before  Payload in flight before the SACK.
 * @param advanced       The cumulative TSN moved forward.
 * @param cumulative_tsn Cumulative TSN of the SACK.
 */
void nethernet_sctp_congestion_on_ack(nethernet_sctp_congestion *congestion, size_t acked_bytes, size_t flight_before,
                                      bool advanced, uint32_t cumulative_tsn);

/**
 * @brief Shrinks the window on a fast retransmit, once per recovery.
 *
 * @param congestion       Controller.
 * @param highest_sent_tsn Highest TSN outstanding when the loss was detected.
 */
void nethernet_sctp_congestion_on_fast_retransmit(nethernet_sctp_congestion *congestion, uint32_t highest_sent_tsn);

/** @brief Collapses the window to one packet after a retransmission timeout. */
void nethernet_sctp_congestion_on_timeout(nethernet_sctp_congestion *congestion);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_CONGESTION_H */
