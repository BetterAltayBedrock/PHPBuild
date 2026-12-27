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
 * @file test_listener_gate.c
 * @brief Tests of the rate of offers per address of a listener.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "api/listener/listener_gate.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_listener_gate gate;

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
}

void tearDown(void)
{
    nethernet_listener_gate_dispose(&gate);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static nethernet_address ipv4(const uint8_t last, const uint16_t port)
{
    nethernet_address address;

    memset(&address, 0, sizeof(address));
    address.family = NETHERNET_ADDRESS_IPV4;
    address.port = port;
    address.ip[0] = 203;
    address.ip[1] = 0;
    address.ip[2] = 113;
    address.ip[3] = last;

    return address;
}

static void test_an_address_gets_its_burst_then_its_rate(void)
{
    const nethernet_address peer = ipv4(7, 50000);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_gate_init(&gate, &allocator, 3, 0));

    for (int offer = 0; offer < 3; offer++) {
        TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &peer, 1000));
    }

    TEST_ASSERT_FALSE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &peer, 1000));

    /* One third of a second gives back one offer; the port does not make another address. */
    const nethernet_address same = ipv4(7, 50001);

    TEST_ASSERT_FALSE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &same, 1300));
    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &same, 1334));
    TEST_ASSERT_FALSE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &same, 1334));

    /* A long pause refills up to the burst, never past it. */
    for (int offer = 0; offer < 3; offer++) {
        TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &peer, 100000));
    }

    TEST_ASSERT_FALSE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &peer, 100000));
}

static void test_addresses_are_counted_apart_and_the_table_stays_bounded(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_gate_init(&gate, &allocator, 1, 0));

    /* Far more addresses than slots: the table replaces the idle ones and every new address gets its offer. */
    for (uint32_t index = 0; index < 4U * NETHERNET_LISTENER_GATE_SLOTS; index++) {
        nethernet_address peer = ipv4(0, 1);

        peer.ip[1] = (uint8_t)(index >> 16U);
        peer.ip[2] = (uint8_t)(index >> 8U);
        peer.ip[3] = (uint8_t)index;
        TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &peer, 5000U + index));
    }

    const nethernet_address one = ipv4(1, 1);
    const nethernet_address two = ipv4(2, 1);

    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &one, 100000));
    TEST_ASSERT_FALSE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &one, 100000));
    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &two, 100000));
}

static nethernet_address ipv6(const uint8_t prefix_last, const uint8_t host_last)
{
    nethernet_address address;

    memset(&address, 0, sizeof(address));
    address.family = NETHERNET_ADDRESS_IPV6;
    address.port = 1;
    address.ip[0] = 0x20;
    address.ip[1] = 0x01;
    address.ip[2] = 0x0d;
    address.ip[3] = 0xb8;
    address.ip[7] = prefix_last;
    address.ip[15] = host_last;

    return address;
}

/* Every IPv6 customer holds at least a /64, so an address of its own would be a free bucket. */
static void test_ipv6_addresses_of_one_prefix_share_a_bucket(void)
{
    const nethernet_address one = ipv6(1, 1);
    const nethernet_address neighbour = ipv6(1, 2);
    const nethernet_address other = ipv6(2, 1);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_gate_init(&gate, &allocator, 1, 0));
    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &one, 1000));
    TEST_ASSERT_FALSE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &neighbour, 1000));
    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &other, 1000));
}

static void test_a_gate_that_is_off_or_an_unknown_address_lets_everything_through(void)
{
    nethernet_address unknown;

    memset(&unknown, 0, sizeof(unknown));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_gate_init(&gate, &allocator, 0, 0));

    for (int offer = 0; offer < 100; offer++) {
        const nethernet_address peer = ipv4(9, 1);

        TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &peer, 1));
    }

    nethernet_listener_gate_dispose(&gate);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_gate_init(&gate, &allocator, 1, 0));
    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &unknown, 1));
    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &unknown, 1));
}

static bool admit(const nethernet_signaling_form form, const nethernet_address *peer)
{
    return nethernet_listener_gate_admit(&gate, form, peer, 1000);
}

static void test_a_flooding_address_does_not_spend_the_total(void)
{
    const nethernet_address flood = ipv4(1, 1);
    const nethernet_address one = ipv4(2, 1);
    const nethernet_address two = ipv4(3, 1);
    const nethernet_address three = ipv4(4, 1);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_gate_init(&gate, &allocator, 1, 3));
    TEST_ASSERT_TRUE(admit(NETHERNET_SIGNALING_ENDPOINT, &flood));

    for (int offer = 0; offer < 100; offer++) {
        TEST_ASSERT_FALSE(admit(NETHERNET_SIGNALING_ENDPOINT, &flood));
    }

    TEST_ASSERT_TRUE(admit(NETHERNET_SIGNALING_ENDPOINT, &one));
    TEST_ASSERT_TRUE(admit(NETHERNET_SIGNALING_ENDPOINT, &two));
    TEST_ASSERT_FALSE(admit(NETHERNET_SIGNALING_ENDPOINT, &three));

    /* The total refills with time like the bucket of an address. */
    TEST_ASSERT_TRUE(nethernet_listener_gate_admit(&gate, NETHERNET_SIGNALING_ENDPOINT, &three, 2000));
}

/* LAN sources may be forged and Xbox offers have no address, so their totals must not be those of the endpoint. */
static void test_every_form_spends_its_own_total(void)
{
    const nethernet_address player = ipv4(9, 1);
    const nethernet_address none = {.family = NETHERNET_ADDRESS_UNSPECIFIED};

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_gate_init(&gate, &allocator, 5, 2));

    for (uint8_t last = 1; last <= 2; last++) {
        const nethernet_address forged = ipv4(last, 1);

        TEST_ASSERT_TRUE(admit(NETHERNET_SIGNALING_LAN, &forged));
        TEST_ASSERT_TRUE(admit(NETHERNET_SIGNALING_XBOX, &none));
    }

    TEST_ASSERT_FALSE(admit(NETHERNET_SIGNALING_LAN, &player));
    TEST_ASSERT_FALSE(admit(NETHERNET_SIGNALING_XBOX, &none));
    TEST_ASSERT_TRUE(admit(NETHERNET_SIGNALING_ENDPOINT, &player));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_an_address_gets_its_burst_then_its_rate);
    RUN_TEST(test_addresses_are_counted_apart_and_the_table_stays_bounded);
    RUN_TEST(test_ipv6_addresses_of_one_prefix_share_a_bucket);
    RUN_TEST(test_a_flooding_address_does_not_spend_the_total);
    RUN_TEST(test_every_form_spends_its_own_total);
    RUN_TEST(test_a_gate_that_is_off_or_an_unknown_address_lets_everything_through);

    return UNITY_END();
}
