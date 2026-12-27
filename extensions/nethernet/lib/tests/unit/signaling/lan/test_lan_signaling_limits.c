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
 * @file test_lan_signaling_limits.c
 * @brief Tests of the limits of LAN signaling: discovery requests with forged sources must not flood anybody.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/runtime.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "signaling/lan/lan_signaling.h"
#include "unity.h"

static nethernet_runtime *runtime;
static uint32_t responses;

static void on_signal(void *context, const uint64_t sender_id, const nethernet_address *source,
                      const nethernet_negotiation_signal *signal)
{
    (void)context;
    (void)sender_id;
    (void)source;
    (void)signal;
}

static void on_response(void *context, const uint64_t sender_id, const nethernet_address *source, const uint8_t *data,
                        const size_t size)
{
    (void)context;
    (void)sender_id;
    (void)source;
    (void)data;
    (void)size;
    responses++;
}

static nethernet_lan_signaling *open_signaling(const uint64_t network_id)
{
    const nethernet_lan_signaling_events events = {.on_signal = on_signal, .on_response = on_response};
    const nethernet_address bind = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    nethernet_lan_signaling *signaling = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_signaling_open(nethernet_runtime_worker_at(runtime, 0),
                                                       nethernet_runtime_allocator(runtime), &bind, network_id,
                                                       &events, NULL, &signaling));

    return signaling;
}

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    responses = 0;
}

void tearDown(void)
{
    nethernet_runtime_destroy(runtime);
}

static void test_discovery_answers_have_a_rate(void)
{
    enum { requests = 1000, batch = 20 };
    static const uint8_t announcement[] = {1, 2, 3, 4};
    nethernet_lan_signaling *server = open_signaling(1);
    nethernet_lan_signaling *client = open_signaling(2);
    const nethernet_address destination = nethernet_lan_signaling_local_address(server);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_signaling_set_server_data(server, announcement, sizeof(announcement)));
    const uint64_t start = nethernet_monotonic_clock_now_ms();

    for (int request = 0; request < requests; request++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_signaling_request(client, &destination));

        if (request % batch == 0) {
            TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 0));
        }
    }

    for (int round = 0; round < 20; round++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 1));
    }

    /* The seconds of the server do not begin with this test, so one more than elapsed may have been touched. */
    const uint64_t seconds = ((nethernet_monotonic_clock_now_ms() - start) / 1000) + 2;
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(1, responses);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32((uint32_t)seconds * NETHERNET_LAN_DISCOVERY_REPLIES_PER_SECOND, responses);

    nethernet_lan_signaling_close(client);
    nethernet_lan_signaling_close(server);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_discovery_answers_have_a_rate);

    return UNITY_END();
}
