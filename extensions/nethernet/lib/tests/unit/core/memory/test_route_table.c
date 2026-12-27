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
 * @file test_route_table.c
 * @brief Tests for the route table.
 */

#include "core/memory/route_table.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void test_insert_find_remove_and_grow(void)
{
    static nethernet_route_node nodes[200];
    static int owners[200];
    nethernet_route_table table;
    nethernet_route_table_init(&table, &allocator);
    TEST_ASSERT_NULL(nethernet_route_table_find(&table, "x", 1));

    for (uint32_t index = 0; index < 200; ++index) {
        TEST_ASSERT_TRUE(nethernet_route_node_set(&nodes[index], &index, sizeof(index), &owners[index]));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_route_table_insert(&table, &nodes[index]));
    }

    TEST_ASSERT_EQUAL_size_t(200, table.count);

    for (uint32_t index = 0; index < 200; ++index) {
        TEST_ASSERT_EQUAL_PTR(&owners[index], nethernet_route_table_find(&table, &index, sizeof(index)));
    }

    uint32_t key = 77;
    nethernet_route_table_remove(&table, &nodes[77]);
    nethernet_route_table_remove(&table, &nodes[77]);
    TEST_ASSERT_NULL(nethernet_route_table_find(&table, &key, sizeof(key)));
    TEST_ASSERT_FALSE(nethernet_route_node_set(&nodes[5], "y", 1, NULL));

    nethernet_route_node replacement;
    replacement.inserted = false;
    key = 5;
    TEST_ASSERT_TRUE(nethernet_route_node_set(&replacement, &key, sizeof(key), &owners[0]));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_route_table_insert(&table, &replacement));
    TEST_ASSERT_EQUAL_PTR(&owners[0], nethernet_route_table_find(&table, &key, sizeof(key)));
    TEST_ASSERT_FALSE(nodes[5].inserted);
    TEST_ASSERT_EQUAL_size_t(199, table.count);
    nethernet_route_table_release(&table);
    TEST_ASSERT_FALSE(nodes[0].inserted);
}

static void test_buckets_return_after_a_peak(void)
{
    static nethernet_route_node nodes[1000];
    nethernet_route_table table;
    nethernet_route_table_init(&table, &allocator);
    const size_t before = counter.live_bytes;

    for (uint32_t index = 0; index < 1000; ++index) {
        TEST_ASSERT_TRUE(nethernet_route_node_set(&nodes[index], &index, sizeof(index), &nodes[index]));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_route_table_insert(&table, &nodes[index]));
    }

    TEST_ASSERT_EQUAL_size_t(1024, table.bucket_count);

    for (uint32_t index = 0; index < 990; ++index) {
        nethernet_route_table_remove(&table, &nodes[index]);
    }

    TEST_ASSERT_EQUAL_size_t(64, table.bucket_count);

    for (uint32_t index = 990; index < 1000; ++index) {
        TEST_ASSERT_EQUAL_PTR(&nodes[index], nethernet_route_table_find(&table, &index, sizeof(index)));
    }

    const uint32_t gone = 990;
    counter.allowed = 0;
    nethernet_route_table_remove(&table, &nodes[990]);
    TEST_ASSERT_NULL(nethernet_route_table_find(&table, &gone, sizeof(gone)));
    TEST_ASSERT_EQUAL_size_t(64, table.bucket_count);
    counter.allowed = SIZE_MAX;

    for (uint32_t index = 991; index < 1000; ++index) {
        nethernet_route_table_remove(&table, &nodes[index]);
    }

    TEST_ASSERT_EQUAL_size_t(16, table.bucket_count);
    TEST_ASSERT_EQUAL_size_t(0, table.count);
    nethernet_route_table_release(&table);
    TEST_ASSERT_EQUAL_size_t(before, counter.live_bytes);
}

static void test_rejects_long_keys_and_reports_memory_failure(void)
{
    nethernet_route_node node = {0};
    const uint8_t long_key[NETHERNET_ROUTE_KEY_LIMIT + 1] = {0};
    TEST_ASSERT_FALSE(nethernet_route_node_set(&node, long_key, sizeof(long_key), NULL));
    nethernet_route_table table;
    nethernet_route_table_init(&table, &allocator);
    TEST_ASSERT_TRUE(nethernet_route_node_set(&node, "k", 1, &table));
    counter.allowed = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY, nethernet_route_table_insert(&table, &node));
    TEST_ASSERT_FALSE(node.inserted);
    nethernet_route_table_release(&table);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_insert_find_remove_and_grow);
    RUN_TEST(test_buckets_return_after_a_peak);
    RUN_TEST(test_rejects_long_keys_and_reports_memory_failure);

    return UNITY_END();
}
