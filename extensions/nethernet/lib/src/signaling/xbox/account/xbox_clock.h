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
 * @file xbox_clock.h
 * @brief Clock of an Xbox account: the system time corrected with the Date header of the services, so that request
 * signatures and token lifetimes hold on a machine whose clock is wrong.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_CLOCK_H
#define NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "core/concurrency/atomic.h"
#include "web/http/http_message.h"

/** @brief Difference to the services below which the system clock is used as it is, in seconds. */
#define NETHERNET_XBOX_CLOCK_TOLERANCE_S 5

/** @brief Clock; readable from any thread, corrected on the account worker. */
typedef struct nethernet_xbox_clock {
    nethernet_atomic_u64 skew_s; /**< Service time minus system time, as a two's complement value. */
} nethernet_xbox_clock;

/**
 * @brief Takes the time of a service from the Date header of a response.
 *
 * @param clock    Clock.
 * @param response Response of a service.
 * @param system_s System time when the response arrived, in Unix seconds.
 * @return True when the correction changed by more than NETHERNET_XBOX_CLOCK_TOLERANCE_S.
 */
bool nethernet_xbox_clock_observe(nethernet_xbox_clock *clock, const nethernet_http_message *response,
                                  int64_t system_s);

/** @brief Returns the correction applied to the system time, in seconds. */
int64_t nethernet_xbox_clock_skew_s(const nethernet_xbox_clock *clock);

/** @brief Returns the system time in Unix seconds. */
int64_t nethernet_xbox_clock_system_s(void);

/** @brief Returns the corrected time in Unix seconds. */
int64_t nethernet_xbox_clock_now_s(const nethernet_xbox_clock *clock);

/** @brief Returns the corrected time in nanoseconds since 1970. */
int64_t nethernet_xbox_clock_now_ns(const nethernet_xbox_clock *clock);

#endif /* NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_CLOCK_H */
