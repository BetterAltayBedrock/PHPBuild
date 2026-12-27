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
 * @file test_log_categories.c
 * @brief Tests of the categories of libnethernet in the logger of the application.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/log/logger.h"
#include "core/log/log_categories.h"
#include "unity.h"

static nethernet_log_logger destination;
static int written;

void setUp(void)
{
    written = 0;
}

void tearDown(void) {}

static void count_records(void *user, const nethernet_log_category *category, const nethernet_log_entry *entry)
{
    (void)user;
    (void)category;
    (void)entry;
    written++;
}

static void logger_make(const uint32_t category_limit)
{
    nethernet_log_logger_init(&destination, NETHERNET_LOG_LEVEL_INFO, count_records, NULL);
    destination.category_count = NETHERNET_LOG_CATEGORY_LIMIT - category_limit;
}

static void test_without_a_logger_every_category_is_null(void)
{
    nethernet_log_categories categories;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_log_categories_init(&categories, NULL));

    for (int category = 0; category < NETHERNET_LOG_CATEGORY_COUNT; category++) {
        TEST_ASSERT_NULL(nethernet_log_categories_get(&categories, (nethernet_log_category_id)category));
    }

    TEST_ASSERT_NULL(nethernet_log_categories_get(NULL, NETHERNET_LOG_RUNTIME));
}

static void test_categories_carry_the_net_prefix(void)
{
    nethernet_log_categories categories;

    logger_make(NETHERNET_LOG_CATEGORY_LIMIT);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_log_categories_init(&categories, &destination));

    const nethernet_log_text runtime = nethernet_log_categories_get(&categories, NETHERNET_LOG_RUNTIME)->name;
    const nethernet_log_text dial = nethernet_log_categories_get(&categories, NETHERNET_LOG_DIAL)->name;

    TEST_ASSERT_EQUAL_MEMORY("net.runtime", runtime.data, runtime.size);
    TEST_ASSERT_EQUAL_MEMORY("net.dial", dial.data, dial.size);
    TEST_ASSERT_NULL(nethernet_log_categories_get(&categories, NETHERNET_LOG_CATEGORY_COUNT));
}

static void test_a_full_logger_is_reported(void)
{
    nethernet_log_categories categories;

    logger_make(3U);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED, nethernet_log_categories_init(&categories, &destination));
    TEST_ASSERT_NULL(nethernet_log_categories_get(&categories, NETHERNET_LOG_RUNTIME));
}

static void test_records_below_the_level_are_not_written(void)
{
    nethernet_log_categories categories;

    logger_make(NETHERNET_LOG_CATEGORY_LIMIT);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_log_categories_init(&categories, &destination));

    nethernet_log_category *const category = nethernet_log_categories_get(&categories, NETHERNET_LOG_RUNTIME);

    NETHERNET_LOG_MESSAGE(category, NETHERNET_LOG_LEVEL_DEBUG, "hidden");
    TEST_ASSERT_EQUAL_INT(0, written);
    NETHERNET_LOG_MESSAGE(category, NETHERNET_LOG_LEVEL_INFO, "written");
    TEST_ASSERT_EQUAL_INT(1, written);
    NETHERNET_LOG_MESSAGE(NULL, NETHERNET_LOG_LEVEL_ERROR, "no category");
    TEST_ASSERT_EQUAL_INT(1, written);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_without_a_logger_every_category_is_null);
    RUN_TEST(test_categories_carry_the_net_prefix);
    RUN_TEST(test_a_full_logger_is_reported);
    RUN_TEST(test_records_below_the_level_are_not_written);

    return UNITY_END();
}
