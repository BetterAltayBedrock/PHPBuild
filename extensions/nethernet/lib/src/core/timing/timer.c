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
 * @file timer.c
 * @brief Timer record scheduled on a nethernet_timer_wheel.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/timing/timer.h"

#include <stddef.h>

void nethernet_timer_init(nethernet_timer *timer, const nethernet_timer_handler handler, void *context)
{
    *timer = (nethernet_timer){.handler = handler, .context = context};
}

bool nethernet_timer_is_armed(const nethernet_timer *timer)
{
    return timer->list != NULL;
}

uint64_t nethernet_timer_deadline(const nethernet_timer *timer)
{
    return timer->deadline_ms;
}
