/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file timer.c
 * @brief Timer record scheduled on a nethernet_timer_wheel.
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
