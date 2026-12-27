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
 * @file timer_wheel.c
 * @brief Hierarchical timer wheel.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/timing/timer_wheel.h"

#include <stddef.h>

#define TIMER_WHEEL_SLOT_BITS    6u
#define TIMER_WHEEL_SLOT_MASK    63u
#define TIMER_WHEEL_FIRING_LEVEL ((uint8_t)NETHERNET_TIMER_WHEEL_LEVELS)
#define TIMER_WHEEL_HORIZON      ((uint64_t)1 << (TIMER_WHEEL_SLOT_BITS * NETHERNET_TIMER_WHEEL_LEVELS))

static void timer_list_push(nethernet_timer_list *list, nethernet_timer *timer)
{
    timer->previous = NULL;
    timer->next = list->first;

    if (list->first != NULL) {
        list->first->previous = timer;
    }

    list->first = timer;
    timer->list = list;
}

static void timer_wheel_unlink(nethernet_timer_wheel *wheel, nethernet_timer *timer)
{
    nethernet_timer_list *list = timer->list;

    if (timer->previous != NULL) {
        timer->previous->next = timer->next;
    } else {
        list->first = timer->next;
    }

    if (timer->next != NULL) {
        timer->next->previous = timer->previous;
    }

    if (list->first == NULL && list->level < TIMER_WHEEL_FIRING_LEVEL) {
        wheel->occupied[list->level] &= ~((uint64_t)1 << list->slot);
    }

    timer->next = NULL;
    timer->previous = NULL;
    timer->list = NULL;
}

/* Places a timer whose deadline is not before the wheel time. */
static void timer_wheel_place(nethernet_timer_wheel *wheel, nethernet_timer *timer)
{
    uint64_t target = timer->deadline_ms;

    if (target - wheel->now_ms >= TIMER_WHEEL_HORIZON) {
        target = wheel->now_ms + TIMER_WHEEL_HORIZON - 1;
    }

    const uint64_t delta = target - wheel->now_ms;
    unsigned level = 0;

    while (level + 1 < NETHERNET_TIMER_WHEEL_LEVELS &&
           delta >= ((uint64_t)1 << (TIMER_WHEEL_SLOT_BITS * (level + 1)))) {
        level++;
    }

    const unsigned slot = (unsigned)((target >> (TIMER_WHEEL_SLOT_BITS * level)) & TIMER_WHEEL_SLOT_MASK);
    timer_list_push(&wheel->slots[level][slot], timer);
    wheel->occupied[level] |= (uint64_t)1 << slot;
}

void nethernet_timer_wheel_init(nethernet_timer_wheel *wheel, const uint64_t now_ms)
{
    for (unsigned level = 0; level < NETHERNET_TIMER_WHEEL_LEVELS; level++) {
        for (unsigned slot = 0; slot < NETHERNET_TIMER_WHEEL_SLOTS; slot++) {
            wheel->slots[level][slot] =
                (nethernet_timer_list){.first = NULL, .level = (uint8_t)level, .slot = (uint8_t)slot};
        }

        wheel->occupied[level] = 0;
    }

    wheel->now_ms = now_ms;
    wheel->armed_count = 0;
}

void nethernet_timer_wheel_arm(nethernet_timer_wheel *wheel, nethernet_timer *timer, const uint64_t deadline_ms)
{
    nethernet_timer_wheel_cancel(wheel, timer);

    timer->deadline_ms = deadline_ms > wheel->now_ms ? deadline_ms : wheel->now_ms + 1;
    timer_wheel_place(wheel, timer);
    wheel->armed_count++;
}

void nethernet_timer_wheel_cancel(nethernet_timer_wheel *wheel, nethernet_timer *timer)
{
    if (timer->list == NULL) {
        return;
    }

    timer_wheel_unlink(wheel, timer);
    wheel->armed_count--;
}

static void timer_wheel_cascade(nethernet_timer_wheel *wheel, const unsigned level, const unsigned slot)
{
    const nethernet_timer_list *list = &wheel->slots[level][slot];

    while (list->first != NULL) {
        nethernet_timer *timer = list->first;
        timer_wheel_unlink(wheel, timer);
        timer_wheel_place(wheel, timer);
    }
}

static void timer_wheel_fire_slot(nethernet_timer_wheel *wheel, const unsigned slot)
{
    const nethernet_timer_list *list = &wheel->slots[0][slot];

    if (list->first == NULL) {
        return;
    }

    /* Detach the slot first: handlers may arm timers into this same slot for a later rotation. */
    nethernet_timer_list firing = {.first = NULL, .level = TIMER_WHEEL_FIRING_LEVEL, .slot = 0};

    while (list->first != NULL) {
        nethernet_timer *timer = list->first;
        timer_wheel_unlink(wheel, timer);
        timer_list_push(&firing, timer);
    }

    while (firing.first != NULL) {
        nethernet_timer *timer = firing.first;
        timer_wheel_unlink(wheel, timer);
        wheel->armed_count--;
        timer->handler(timer, timer->context);
    }
}

static void timer_wheel_process_tick(nethernet_timer_wheel *wheel, const uint64_t tick)
{
    for (unsigned level = NETHERNET_TIMER_WHEEL_LEVELS - 1; level > 0; level--) {
        const uint64_t span_mask = ((uint64_t)1 << (TIMER_WHEEL_SLOT_BITS * level)) - 1;

        if ((tick & span_mask) == 0) {
            const unsigned slot = (unsigned)((tick >> (TIMER_WHEEL_SLOT_BITS * level)) & TIMER_WHEEL_SLOT_MASK);
            timer_wheel_cascade(wheel, level, slot);
        }
    }

    timer_wheel_fire_slot(wheel, (unsigned)(tick & TIMER_WHEEL_SLOT_MASK));
}

/* Next tick after the wheel time that holds level-0 timers or crosses a level-0 rotation. */
static uint64_t timer_wheel_next_tick(const nethernet_timer_wheel *wheel)
{
    const uint64_t boundary = (wheel->now_ms | TIMER_WHEEL_SLOT_MASK) + 1;
    const unsigned current = (unsigned)(wheel->now_ms & TIMER_WHEEL_SLOT_MASK);

    if (current == TIMER_WHEEL_SLOT_MASK) {
        return boundary;
    }

    const uint64_t ahead = wheel->occupied[0] & (~(uint64_t)0 << (current + 1));

    if (ahead == 0) {
        return boundary;
    }

    unsigned slot = 0;

    while ((ahead & ((uint64_t)1 << slot)) == 0) {
        slot++;
    }

    return wheel->now_ms - current + slot;
}

void nethernet_timer_wheel_advance(nethernet_timer_wheel *wheel, const uint64_t now_ms)
{
    while (wheel->now_ms < now_ms) {
        const uint64_t tick = wheel->armed_count == 0 ? UINT64_MAX : timer_wheel_next_tick(wheel);

        if (tick > now_ms) {
            wheel->now_ms = now_ms;

            break;
        }

        wheel->now_ms = tick;
        timer_wheel_process_tick(wheel, tick);
    }
}

uint64_t nethernet_timer_wheel_next_deadline(const nethernet_timer_wheel *wheel)
{
    if (wheel->armed_count == 0) {
        return UINT64_MAX;
    }

    return timer_wheel_next_tick(wheel);
}

uint64_t nethernet_timer_wheel_now(const nethernet_timer_wheel *wheel)
{
    return wheel->now_ms;
}

uint32_t nethernet_timer_wheel_armed_count(const nethernet_timer_wheel *wheel)
{
    return wheel->armed_count;
}
