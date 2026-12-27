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
 * @file sctp_rto.c
 * @brief Retransmission timeout estimator.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_rto.h"

#include "transport/sctp/sctp_constants.h"

static uint64_t rto_clamp(const uint64_t value)
{
    if (value < NETHERNET_SCTP_RTO_MIN_MS) {
        return NETHERNET_SCTP_RTO_MIN_MS;
    }

    return value > NETHERNET_SCTP_RTO_MAX_MS ? NETHERNET_SCTP_RTO_MAX_MS : value;
}

void nethernet_sctp_rto_init(nethernet_sctp_rto *rto)
{
    *rto = (nethernet_sctp_rto){.timeout = NETHERNET_SCTP_RTO_INITIAL_MS};
}

void nethernet_sctp_rto_sample(nethernet_sctp_rto *rto, const uint64_t rtt_ms)
{
    if (!rto->measured) {
        rto->smoothed = rtt_ms;
        rto->variation = rtt_ms / 2;
        rto->measured = true;
    } else {
        const uint64_t difference = rto->smoothed > rtt_ms ? rto->smoothed - rtt_ms : rtt_ms - rto->smoothed;
        rto->variation = ((3 * rto->variation) + difference) / 4;
        rto->smoothed = ((7 * rto->smoothed) + rtt_ms) / 8;
    }

    const uint64_t spread = 4 * rto->variation;
    rto->timeout = rto_clamp(rto->smoothed + (spread > 0 ? spread : 1));
}

void nethernet_sctp_rto_back_off(nethernet_sctp_rto *rto)
{
    rto->timeout = rto_clamp(rto->timeout * 2);
}
