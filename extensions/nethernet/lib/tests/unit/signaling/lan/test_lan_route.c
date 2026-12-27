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
 * @file test_lan_route.c
 * @brief Tests of the destination choice for LAN signaling packets.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/lan/lan_route.h"
#include "unity.h"

static const nethernet_address host_addresses[] = {
    {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {192, 168, 1, 10}},
    {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {10, 0, 0, 5}},
};

static nethernet_address ipv4(const uint8_t a, const uint8_t b, const uint8_t c, const uint8_t d, const uint16_t port)
{
    return (nethernet_address){.family = NETHERNET_ADDRESS_IPV4, .port = port, .scope_id = 0, .ip = {a, b, c, d}};
}

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void test_other_hosts_keep_their_address(void)
{
    const nethernet_address peer = ipv4(192, 168, 1, 20, 7551);
    const nethernet_address route = nethernet_lan_route(&peer, 7551, host_addresses, 2);
    TEST_ASSERT_TRUE(nethernet_address_equal(&peer, &route));
}

static void test_this_host_on_the_shared_port_is_reached_by_broadcast(void)
{
    const nethernet_address broadcast = ipv4(255, 255, 255, 255, 7551);
    const nethernet_address peer = ipv4(10, 0, 0, 5, 7551);
    nethernet_address route = nethernet_lan_route(&peer, 7551, host_addresses, 2);
    TEST_ASSERT_TRUE(nethernet_address_equal(&broadcast, &route));

    const nethernet_address loopback = ipv4(127, 0, 0, 1, 7551);
    route = nethernet_lan_route(&loopback, 7551, host_addresses, 0);
    TEST_ASSERT_TRUE(nethernet_address_equal(&broadcast, &route));
}

static void test_this_host_on_another_port_keeps_its_address(void)
{
    const nethernet_address peer = ipv4(192, 168, 1, 10, 50000);
    const nethernet_address route = nethernet_lan_route(&peer, 7551, host_addresses, 2);
    TEST_ASSERT_TRUE(nethernet_address_equal(&peer, &route));
}

static void test_ipv6_peers_keep_their_address(void)
{
    const nethernet_address peer = {.family = NETHERNET_ADDRESS_IPV6, .port = 7551, .scope_id = 0, .ip = {[15] = 1}};
    const nethernet_address route = nethernet_lan_route(&peer, 7551, host_addresses, 2);
    TEST_ASSERT_TRUE(nethernet_address_equal(&peer, &route));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_other_hosts_keep_their_address);
    RUN_TEST(test_this_host_on_the_shared_port_is_reached_by_broadcast);
    RUN_TEST(test_this_host_on_another_port_keeps_its_address);
    RUN_TEST(test_ipv6_peers_keep_their_address);

    return UNITY_END();
}
