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
 * @file test_timer_wheel.c
 * @brief Tests for the hierarchical timer wheel.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>

#include "core/timing/timer_wheel.h"
#include "unity.h"

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

typedef struct fire_log {
    uint64_t fired_at[64];
    nethernet_timer *timers[64];
    int count;
    nethernet_timer_wheel *wheel;
} fire_log;

static void record_fire(nethernet_timer *timer, void *context)
{
    fire_log *log = context;
    log->timers[log->count] = timer;
    log->fired_at[log->count] = nethernet_timer_wheel_now(log->wheel);
    log->count++;
}

static void test_fires_at_the_deadline_and_not_before(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 1000);
    fire_log log = {.wheel = &wheel};
    nethernet_timer timer;
    nethernet_timer_init(&timer, record_fire, &log);

    nethernet_timer_wheel_arm(&wheel, &timer, 1050);
    TEST_ASSERT_TRUE(nethernet_timer_is_armed(&timer));
    TEST_ASSERT_EQUAL_UINT64(1050, nethernet_timer_deadline(&timer));
    nethernet_timer_wheel_advance(&wheel, 1049);
    TEST_ASSERT_EQUAL_INT(0, log.count);
    nethernet_timer_wheel_advance(&wheel, 1050);
    TEST_ASSERT_EQUAL_INT(1, log.count);
    TEST_ASSERT_EQUAL_UINT64(1050, log.fired_at[0]);
    TEST_ASSERT_FALSE(nethernet_timer_is_armed(&timer));
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_timer_wheel_armed_count(&wheel));
}

static void test_past_deadlines_fire_on_the_next_tick(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 500);
    fire_log log = {.wheel = &wheel};
    nethernet_timer timer;
    nethernet_timer_init(&timer, record_fire, &log);

    nethernet_timer_wheel_arm(&wheel, &timer, 10);
    nethernet_timer_wheel_advance(&wheel, 500);
    TEST_ASSERT_EQUAL_INT(0, log.count);
    nethernet_timer_wheel_advance(&wheel, 501);
    TEST_ASSERT_EQUAL_INT(1, log.count);
}

static void test_fires_in_deadline_order_across_levels(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 0);
    fire_log log = {.wheel = &wheel};
    const uint64_t deadlines[] = {300000, 5, 70, 4096, 64, 63, 262143, 262144, 17000000, 4095};
    enum { count = sizeof(deadlines) / sizeof(deadlines[0]) };
    nethernet_timer timers[count];

    for (int index = 0; index < count; index++) {
        nethernet_timer_init(&timers[index], record_fire, &log);
        nethernet_timer_wheel_arm(&wheel, &timers[index], deadlines[index]);
    }

    nethernet_timer_wheel_advance(&wheel, 20000000);
    TEST_ASSERT_EQUAL_INT(count, log.count);

    for (int index = 0; index < count; index++) {
        TEST_ASSERT_EQUAL_UINT64(nethernet_timer_deadline(log.timers[index]), log.fired_at[index]);

        if (index > 0) {
            TEST_ASSERT_GREATER_OR_EQUAL_UINT64(log.fired_at[index - 1], log.fired_at[index]);
        }
    }
}

static void test_cancel_prevents_firing(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 0);
    fire_log log = {.wheel = &wheel};
    nethernet_timer near_timer;
    nethernet_timer far_timer;
    nethernet_timer_init(&near_timer, record_fire, &log);
    nethernet_timer_init(&far_timer, record_fire, &log);

    nethernet_timer_wheel_arm(&wheel, &near_timer, 10);
    nethernet_timer_wheel_arm(&wheel, &far_timer, 100000);
    nethernet_timer_wheel_cancel(&wheel, &near_timer);
    nethernet_timer_wheel_cancel(&wheel, &far_timer);
    nethernet_timer_wheel_cancel(&wheel, &far_timer);
    nethernet_timer_wheel_advance(&wheel, 200000);

    TEST_ASSERT_EQUAL_INT(0, log.count);
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_timer_wheel_armed_count(&wheel));
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, nethernet_timer_wheel_next_deadline(&wheel));
}

static void test_rearm_moves_the_deadline(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 0);
    fire_log log = {.wheel = &wheel};
    nethernet_timer timer;
    nethernet_timer_init(&timer, record_fire, &log);

    nethernet_timer_wheel_arm(&wheel, &timer, 10);
    nethernet_timer_wheel_arm(&wheel, &timer, 5000);
    TEST_ASSERT_EQUAL_UINT32(1, nethernet_timer_wheel_armed_count(&wheel));
    nethernet_timer_wheel_advance(&wheel, 4999);
    TEST_ASSERT_EQUAL_INT(0, log.count);
    nethernet_timer_wheel_advance(&wheel, 5000);
    TEST_ASSERT_EQUAL_INT(1, log.count);
}

typedef struct periodic_state {
    nethernet_timer_wheel *wheel;
    int fires;
} periodic_state;

static void periodic_fire(nethernet_timer *timer, void *context)
{
    periodic_state *state = context;
    state->fires++;

    if (state->fires < 5) {
        nethernet_timer_wheel_arm(state->wheel, timer, nethernet_timer_wheel_now(state->wheel) + 100);
    }
}

static void test_handler_may_rearm_its_timer(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 0);
    periodic_state state = {.wheel = &wheel};
    nethernet_timer timer;
    nethernet_timer_init(&timer, periodic_fire, &state);

    nethernet_timer_wheel_arm(&wheel, &timer, 100);
    nethernet_timer_wheel_advance(&wheel, 10000);
    TEST_ASSERT_EQUAL_INT(5, state.fires);
}

typedef struct cancel_other_state {
    nethernet_timer_wheel *wheel;
    nethernet_timer *victim;
    int fires;
} cancel_other_state;

static void cancel_other_fire(nethernet_timer *timer, void *context)
{
    (void)timer;
    cancel_other_state *state = context;
    state->fires++;
    nethernet_timer_wheel_cancel(state->wheel, state->victim);
}

static void test_handler_may_cancel_a_timer_due_in_the_same_tick(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 0);
    nethernet_timer first;
    nethernet_timer second;
    cancel_other_state first_state = {.wheel = &wheel, .victim = &second};
    cancel_other_state second_state = {.wheel = &wheel, .victim = &first};
    nethernet_timer_init(&first, cancel_other_fire, &first_state);
    nethernet_timer_init(&second, cancel_other_fire, &second_state);

    nethernet_timer_wheel_arm(&wheel, &first, 30);
    nethernet_timer_wheel_arm(&wheel, &second, 30);
    nethernet_timer_wheel_advance(&wheel, 30);
    TEST_ASSERT_EQUAL_INT(1, first_state.fires + second_state.fires);
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_timer_wheel_armed_count(&wheel));
}

static void test_next_deadline_is_never_late(void)
{
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 0);
    fire_log log = {.wheel = &wheel};
    nethernet_timer near_timer;
    nethernet_timer far_timer;
    nethernet_timer_init(&near_timer, record_fire, &log);
    nethernet_timer_init(&far_timer, record_fire, &log);

    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, nethernet_timer_wheel_next_deadline(&wheel));
    nethernet_timer_wheel_arm(&wheel, &near_timer, 20);
    TEST_ASSERT_EQUAL_UINT64(20, nethernet_timer_wheel_next_deadline(&wheel));
    nethernet_timer_wheel_cancel(&wheel, &near_timer);
    nethernet_timer_wheel_arm(&wheel, &far_timer, 1000000);
    const uint64_t next = nethernet_timer_wheel_next_deadline(&wheel);
    TEST_ASSERT_GREATER_THAN_UINT64(0, next);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(1000000, next);
}

/* Compares the wheel with a brute-force reference over pseudo-random deadlines and steps. */
static uint64_t random_state = 0x9e3779b97f4a7c15ull;

static uint64_t next_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;

    return random_state;
}

typedef struct reference_entry {
    nethernet_timer timer;
    uint64_t deadline;
    uint64_t fired_at;
    bool fired;
} reference_entry;

static nethernet_timer_wheel *reference_wheel;

static void reference_fire(nethernet_timer *timer, void *context)
{
    reference_entry *entry = context;
    (void)timer;
    TEST_ASSERT_FALSE(entry->fired);
    entry->fired = true;
    entry->fired_at = nethernet_timer_wheel_now(reference_wheel);
}

static void test_matches_a_reference_model(void)
{
    enum { entry_count = 2000 };
    static reference_entry entries[entry_count];
    nethernet_timer_wheel wheel;
    nethernet_timer_wheel_init(&wheel, 12345);
    reference_wheel = &wheel;

    for (int index = 0; index < entry_count; index++) {
        static const uint64_t spans[4] = {20000000, 300000, 5000, 64};
        const uint64_t span = spans[index % 4];
        entries[index] = (reference_entry){.deadline = 12346 + (next_random() % span)};
        nethernet_timer_init(&entries[index].timer, reference_fire, &entries[index]);
        nethernet_timer_wheel_arm(&wheel, &entries[index].timer, entries[index].deadline);
    }

    uint64_t now = 12345;

    while (nethernet_timer_wheel_armed_count(&wheel) > 0) {
        const uint64_t next = nethernet_timer_wheel_next_deadline(&wheel);
        TEST_ASSERT_GREATER_THAN_UINT64(now, next);
        now = next + (next_random() % 3);
        nethernet_timer_wheel_advance(&wheel, now);
    }

    for (int index = 0; index < entry_count; index++) {
        TEST_ASSERT_TRUE(entries[index].fired);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT64(entries[index].deadline, entries[index].fired_at);
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(entries[index].deadline + 2, entries[index].fired_at);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_fires_at_the_deadline_and_not_before);
    RUN_TEST(test_past_deadlines_fire_on_the_next_tick);
    RUN_TEST(test_fires_in_deadline_order_across_levels);
    RUN_TEST(test_cancel_prevents_firing);
    RUN_TEST(test_rearm_moves_the_deadline);
    RUN_TEST(test_handler_may_rearm_its_timer);
    RUN_TEST(test_handler_may_cancel_a_timer_due_in_the_same_tick);
    RUN_TEST(test_next_deadline_is_never_late);
    RUN_TEST(test_matches_a_reference_model);

    return UNITY_END();
}
