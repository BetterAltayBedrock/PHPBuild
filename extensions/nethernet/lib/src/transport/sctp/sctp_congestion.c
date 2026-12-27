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
 * @file sctp_congestion.c
 * @brief Congestion window control.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_congestion.h"

#include "transport/sctp/sctp_constants.h"
#include "transport/sctp/sctp_serial.h"

enum {
    packet_bytes = NETHERNET_SCTP_FRAGMENT_LIMIT,
    capped_window = 4 * packet_bytes < 4380 ? 4 * packet_bytes : 4380,
    initial_window = capped_window > 2 * packet_bytes ? capped_window : 2 * packet_bytes,
};

static size_t congestion_reduced(const size_t window)
{
    return window / 2 > 4 * packet_bytes ? window / 2 : 4 * packet_bytes;
}

void nethernet_sctp_congestion_init(nethernet_sctp_congestion *congestion, const size_t peer_window)
{
    *congestion = (nethernet_sctp_congestion){.window = initial_window, .threshold = peer_window};
}

void nethernet_sctp_congestion_on_ack(nethernet_sctp_congestion *congestion, const size_t acked_bytes,
                                      const size_t flight_before, const bool advanced, const uint32_t cumulative_tsn)
{
    if (congestion->in_fast_recovery && nethernet_sctp_tsn_not_after(congestion->recovery_exit, cumulative_tsn)) {
        congestion->in_fast_recovery = false;
    }

    if (!advanced || congestion->in_fast_recovery || flight_before < congestion->window) {
        return;
    }

    if (congestion->window <= congestion->threshold) {
        congestion->window += acked_bytes < packet_bytes ? acked_bytes : packet_bytes;

        return;
    }

    congestion->partial_bytes += acked_bytes;

    if (congestion->partial_bytes >= congestion->window) {
        congestion->partial_bytes -= congestion->window;
        congestion->window += packet_bytes;
    }
}

void nethernet_sctp_congestion_on_fast_retransmit(nethernet_sctp_congestion *congestion,
                                                  const uint32_t highest_sent_tsn)
{
    if (congestion->in_fast_recovery) {
        return;
    }

    congestion->threshold = congestion_reduced(congestion->window);
    congestion->window = congestion->threshold;
    congestion->partial_bytes = 0;
    congestion->in_fast_recovery = true;
    congestion->recovery_exit = highest_sent_tsn;
}

void nethernet_sctp_congestion_on_timeout(nethernet_sctp_congestion *congestion)
{
    congestion->threshold = congestion_reduced(congestion->window);
    congestion->window = packet_bytes;
    congestion->partial_bytes = 0;
    congestion->in_fast_recovery = false;
}
