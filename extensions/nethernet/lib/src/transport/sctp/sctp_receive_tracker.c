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
 * @file sctp_receive_tracker.c
 * @brief Record of the TSNs received from the peer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_receive_tracker.h"

#include <string.h>

#include "transport/sctp/sctp_serial.h"

#define RECEIVE_TRACKER_WINDOW_MASK ((uint32_t)NETHERNET_SCTP_RECEIVE_WINDOW_TSNS - 1u)

static bool receive_tracker_test(const nethernet_sctp_receive_tracker *tracker, const uint32_t tsn)
{
    const uint32_t bit = tsn & RECEIVE_TRACKER_WINDOW_MASK;

    return (tracker->received[bit / 64] >> (bit % 64) & 1u) != 0;
}

static void receive_tracker_assign(nethernet_sctp_receive_tracker *tracker, const uint32_t tsn, const bool value)
{
    const uint32_t bit = tsn & RECEIVE_TRACKER_WINDOW_MASK;
    const uint64_t mask = (uint64_t)1 << (bit % 64);
    tracker->received[bit / 64] = value ? tracker->received[bit / 64] | mask : tracker->received[bit / 64] & ~mask;
}

static void receive_tracker_advance(nethernet_sctp_receive_tracker *tracker)
{
    while (receive_tracker_test(tracker, tracker->cumulative_tsn + 1)) {
        receive_tracker_assign(tracker, tracker->cumulative_tsn + 1, false);
        ++tracker->cumulative_tsn;
    }

    if (nethernet_sctp_tsn_before(tracker->highest_tsn, tracker->cumulative_tsn)) {
        tracker->highest_tsn = tracker->cumulative_tsn;
    }
}

void nethernet_sctp_receive_tracker_init(nethernet_sctp_receive_tracker *tracker, const uint32_t initial_tsn)
{
    memset(tracker, 0, sizeof(*tracker));
    tracker->cumulative_tsn = initial_tsn - 1;
    tracker->highest_tsn = tracker->cumulative_tsn;
}

nethernet_sctp_tsn_verdict nethernet_sctp_receive_tracker_classify(const nethernet_sctp_receive_tracker *tracker,
                                                                   const uint32_t tsn)
{
    if (nethernet_sctp_tsn_not_after(tsn, tracker->cumulative_tsn)) {
        return NETHERNET_SCTP_TSN_DUPLICATE;
    }

    if (tsn - tracker->cumulative_tsn > NETHERNET_SCTP_RECEIVE_WINDOW_TSNS - 1) {
        return NETHERNET_SCTP_TSN_OUTSIDE_WINDOW;
    }

    return receive_tracker_test(tracker, tsn) ? NETHERNET_SCTP_TSN_DUPLICATE : NETHERNET_SCTP_TSN_NEW;
}

void nethernet_sctp_receive_tracker_record(nethernet_sctp_receive_tracker *tracker, const uint32_t tsn)
{
    receive_tracker_assign(tracker, tsn, true);

    if (nethernet_sctp_tsn_before(tracker->highest_tsn, tsn)) {
        tracker->highest_tsn = tsn;
    }

    receive_tracker_advance(tracker);
}

void nethernet_sctp_receive_tracker_note_duplicate(nethernet_sctp_receive_tracker *tracker, const uint32_t tsn)
{
    if (tracker->duplicate_count < NETHERNET_SCTP_DUPLICATE_LIMIT) {
        tracker->duplicates[tracker->duplicate_count++] = tsn;
    }
}

void nethernet_sctp_receive_tracker_forward(nethernet_sctp_receive_tracker *tracker, const uint32_t new_cumulative_tsn)
{
    if (nethernet_sctp_tsn_not_after(new_cumulative_tsn, tracker->cumulative_tsn)) {
        return;
    }

    if (new_cumulative_tsn - tracker->cumulative_tsn >= NETHERNET_SCTP_RECEIVE_WINDOW_TSNS) {
        memset(tracker->received, 0, sizeof(tracker->received));
    } else {
        for (uint32_t tsn = tracker->cumulative_tsn + 1; tsn != new_cumulative_tsn + 1; ++tsn) {
            receive_tracker_assign(tracker, tsn, false);
        }
    }

    tracker->cumulative_tsn = new_cumulative_tsn;
    receive_tracker_advance(tracker);
}

bool nethernet_sctp_receive_tracker_has_gaps(const nethernet_sctp_receive_tracker *tracker)
{
    return tracker->highest_tsn != tracker->cumulative_tsn;
}

void nethernet_sctp_receive_tracker_fill_sack(nethernet_sctp_receive_tracker *tracker, nethernet_sctp_sack_chunk *sack)
{
    sack->cumulative_tsn = tracker->cumulative_tsn;
    sack->gap_count = 0;
    const uint32_t span = tracker->highest_tsn - tracker->cumulative_tsn;
    uint32_t offset = 1;

    while (offset <= span && sack->gap_count < NETHERNET_SCTP_GAP_BLOCK_LIMIT) {
        while (offset <= span && !receive_tracker_test(tracker, tracker->cumulative_tsn + offset)) {
            ++offset;
        }

        const uint32_t start = offset;

        while (offset <= span && receive_tracker_test(tracker, tracker->cumulative_tsn + offset)) {
            ++offset;
        }

        if (start <= span) {
            sack->gaps[sack->gap_count++] =
                (nethernet_sctp_gap_block){.start = (uint16_t)start, .end = (uint16_t)(offset - 1)};
        }
    }

    memcpy(sack->duplicates, tracker->duplicates, tracker->duplicate_count * sizeof(uint32_t));
    sack->duplicate_count = tracker->duplicate_count;
    tracker->duplicate_count = 0;
}
