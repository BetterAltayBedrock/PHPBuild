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
 * @file test_name_resolver.c
 * @brief Tests of name resolution on the helper thread.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/runtime.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/name_resolver/name_resolver.h"
#include "platform/runtime/runtime_access.h"
#include "unity.h"

typedef struct lookup_result {
    bool done;
    nethernet_status status;
    size_t count;
    nethernet_address addresses[NETHERNET_NAME_LOOKUP_ADDRESS_LIMIT];
} lookup_result;

static nethernet_runtime *runtime;
static nethernet_worker *worker;

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    worker = nethernet_runtime_worker_at(runtime, 0);
}

void tearDown(void)
{
    nethernet_runtime_destroy(runtime);
}

static void on_lookup(void *context, const nethernet_status status, const nethernet_address *addresses,
                      const size_t count)
{
    lookup_result *result = context;
    result->done = true;
    result->status = status;
    result->count = count;

    if (count > 0) {
        memcpy(result->addresses, addresses, count * sizeof(nethernet_address));
    }
}

static void wait_for(const lookup_result *result)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 15000;

    while (!result->done && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_TRUE(result->done);
}

static void start(const char *host, const uint16_t port, lookup_result *result)
{
    nethernet_name_lookup *lookup = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_name_lookup_start(nethernet_runtime_name_resolver(runtime), worker, host, port,
                                                      on_lookup, result, &lookup));
    TEST_ASSERT_FALSE(result->done);
}

static void test_literals_skip_the_system(void)
{
    lookup_result ipv4 = {false};
    lookup_result ipv6 = {false};
    start("10.1.2.3", 443, &ipv4);
    start("fe80::1", 80, &ipv6);
    wait_for(&ipv4);
    wait_for(&ipv6);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, ipv4.status);
    TEST_ASSERT_EQUAL_size_t(1, ipv4.count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV4, ipv4.addresses[0].family);
    TEST_ASSERT_EQUAL_UINT8(3, ipv4.addresses[0].ip[3]);
    TEST_ASSERT_EQUAL_UINT16(443, ipv4.addresses[0].port);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ADDRESS_IPV6, ipv6.addresses[0].family);
    TEST_ASSERT_EQUAL_UINT8(0xfe, ipv6.addresses[0].ip[0]);
}

static void test_longest_host_with_colons_is_not_a_literal(void)
{
    char host[NETHERNET_NAME_LOOKUP_HOST_LIMIT + 1];
    lookup_result result = {false};

    memset(host, 'a', sizeof(host) - 1);
    host[1] = ':';
    host[sizeof(host) - 1] = '\0';
    start(host, 80, &result);
    wait_for(&result);
    TEST_ASSERT_NOT_EQUAL(NETHERNET_STATUS_OK, result.status);
    TEST_ASSERT_EQUAL_size_t(0, result.count);
}

static void test_names_are_resolved(void)
{
    lookup_result local = {false};
    start("localhost", 7551, &local);
    wait_for(&local);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, local.status);
    TEST_ASSERT_TRUE(local.count >= 1);

    bool loopback = false;

    for (size_t index = 0; index < local.count; ++index) {
        TEST_ASSERT_EQUAL_UINT16(7551, local.addresses[index].port);
        loopback = loopback ||
                   (local.addresses[index].family == NETHERNET_ADDRESS_IPV4 && local.addresses[index].ip[0] == 127) ||
                   (local.addresses[index].family == NETHERNET_ADDRESS_IPV6 && local.addresses[index].ip[15] == 1);
    }

    TEST_ASSERT_TRUE(loopback);

    lookup_result unknown = {false};
    start("name.invalid", 1, &unknown);
    wait_for(&unknown);
    TEST_ASSERT_TRUE(unknown.status == NETHERNET_STATUS_UNREACHABLE || unknown.status == NETHERNET_STATUS_TIMED_OUT);
    TEST_ASSERT_EQUAL_size_t(0, unknown.count);
}

static void test_cancel_and_arguments(void)
{
    lookup_result cancelled = {false};
    nethernet_name_lookup *lookup = NULL;
    nethernet_name_resolver *resolver = nethernet_runtime_name_resolver(runtime);
    TEST_ASSERT_EQUAL_PTR(resolver, nethernet_runtime_name_resolver(runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_name_lookup_start(resolver, worker, "localhost", 1, on_lookup, &cancelled,
                                                      &lookup));
    nethernet_name_lookup_cancel(lookup);

    lookup_result after = {false};
    start("localhost", 2, &after);
    wait_for(&after);
    TEST_ASSERT_FALSE(cancelled.done);

    char long_name[300];
    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_name_lookup_start(resolver, worker, long_name, 1, on_lookup, &after, &lookup));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_name_lookup_start(resolver, worker, "", 1, on_lookup, &after, &lookup));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_literals_skip_the_system);
    RUN_TEST(test_longest_host_with_colons_is_not_a_literal);
    RUN_TEST(test_names_are_resolved);
    RUN_TEST(test_cancel_and_arguments);

    return UNITY_END();
}
