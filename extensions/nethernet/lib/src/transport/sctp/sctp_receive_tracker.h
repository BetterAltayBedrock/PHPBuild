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
 * @file sctp_receive_tracker.h
 * @brief Record of the TSNs received from the peer, the source of every SACK.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_RECEIVE_TRACKER_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_RECEIVE_TRACKER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "transport/sctp/sctp_sack_chunk.h"

/** @brief TSNs above the cumulative TSN that can be tracked; chunks further ahead are dropped. */
#define NETHERNET_SCTP_RECEIVE_WINDOW_TSNS 4096u

/** @brief How a received TSN relates to what was seen before. */
typedef enum nethernet_sctp_tsn_verdict {
    NETHERNET_SCTP_TSN_NEW = 0,        /**< Not seen before and inside the window. */
    NETHERNET_SCTP_TSN_DUPLICATE,      /**< Already received. */
    NETHERNET_SCTP_TSN_OUTSIDE_WINDOW, /**< Too far ahead to track. */
} nethernet_sctp_tsn_verdict;

/** @brief Tracker state. */
typedef struct nethernet_sctp_receive_tracker {
    uint32_t cumulative_tsn;                                    /**< Highest TSN received with no gap before it. */
    uint32_t highest_tsn;                                       /**< Highest TSN received. */
    size_t duplicate_count;                                     /**< Duplicates to report in the next SACK. */
    uint32_t duplicates[NETHERNET_SCTP_DUPLICATE_LIMIT];        /**< Duplicate TSNs. */
    uint64_t received[NETHERNET_SCTP_RECEIVE_WINDOW_TSNS / 64]; /**< One bit per TSN above the cumulative TSN. */
} nethernet_sctp_receive_tracker;

/**
 * @brief Starts tracking at the initial TSN announced by the peer.
 *
 * @param tracker     Tracker.
 * @param initial_tsn First TSN the peer will send.
 */
void nethernet_sctp_receive_tracker_init(nethernet_sctp_receive_tracker *tracker, uint32_t initial_tsn);

/** @brief Classifies a TSN without recording it. */
nethernet_sctp_tsn_verdict nethernet_sctp_receive_tracker_classify(const nethernet_sctp_receive_tracker *tracker,
                                                                   uint32_t tsn);

/**
 * @brief Records a TSN classified as new and advances the cumulative TSN over contiguous TSNs.
 *
 * @param tracker Tracker.
 * @param tsn     TSN classified as NETHERNET_SCTP_TSN_NEW.
 */
void nethernet_sctp_receive_tracker_record(nethernet_sctp_receive_tracker *tracker, uint32_t tsn);

/** @brief Queues a duplicate TSN for the next SACK; extra duplicates are not reported. */
void nethernet_sctp_receive_tracker_note_duplicate(nethernet_sctp_receive_tracker *tracker, uint32_t tsn);

/**
 * @brief Moves the cumulative TSN forward as requested by a FORWARD TSN.
 *
 * @param tracker            Tracker.
 * @param new_cumulative_tsn TSN up to which everything counts as received; older values are ignored.
 */
void nethernet_sctp_receive_tracker_forward(nethernet_sctp_receive_tracker *tracker, uint32_t new_cumulative_tsn);

/** @brief Returns true when some TSN above the cumulative TSN was received. */
bool nethernet_sctp_receive_tracker_has_gaps(const nethernet_sctp_receive_tracker *tracker);

/**
 * @brief Fills the TSN fields of a SACK and clears the reported duplicates.
 *
 * @param tracker Tracker.
 * @param sack    SACK whose cumulative TSN, gap blocks and duplicates are set.
 */
void nethernet_sctp_receive_tracker_fill_sack(nethernet_sctp_receive_tracker *tracker, nethernet_sctp_sack_chunk *sack);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_RECEIVE_TRACKER_H */
