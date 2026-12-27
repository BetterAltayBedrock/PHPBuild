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
 * @file test_dial_alone.c
 * @brief Tests that a process that only dials or scans needs no listener or account to have run first.
 */

#include <stdbool.h>
#include <stddef.h>

#include "nethernet/nethernet.h"
#include "unity.h"

/* This executable opens no listener and signs no account in before it dials, as a pure client does. */

typedef struct dial_outcome {
    bool closed;
    nethernet_close_reason reason;
} dial_outcome;

void setUp(void)
{
    /* Nothing to prepare: every test builds its own state. */
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    dial_outcome *const outcome = user;

    (void)session;
    outcome->closed = true;
    outcome->reason = reason;
}

static void on_scan_server(const nethernet_lan_server *server, void *user)
{
    (void)server;
    (void)user;
}

static void on_scan_done(const nethernet_status status, void *user)
{
    bool *const done = user;

    (void)status;
    *done = true;
}

static nethernet_runtime *runtime_create(void)
{
    nethernet_runtime_config config;
    nethernet_runtime *runtime = NULL;

    nethernet_runtime_config_init(&config);
    config.worker_count = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));

    return runtime;
}

static void test_endpoint_dial_draws_its_network_id(void)
{
    nethernet_runtime *const runtime = runtime_create();
    nethernet_endpoint_dial_config config;
    dial_outcome outcome = {.closed = false, .reason = NETHERNET_CLOSE_LOCAL};

    nethernet_endpoint_dial_config_init(&config);
    /* Nothing listens on the discard port of the loopback, so the dial ends by itself. */
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:9", &config.server_address));
    config.host = "127.0.0.1:9";
    config.signaling_timeout_ms = 500;
    config.events.on_closed = on_closed;
    config.events.user = &outcome;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_endpoint_dial(runtime, &config));

    for (int round = 0; round < 400 && !outcome.closed; round++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 10));
    }

    TEST_ASSERT_TRUE(outcome.closed);
    nethernet_runtime_destroy(runtime);
}

static void test_lan_dial_draws_its_identifiers(void)
{
    nethernet_runtime *const runtime = runtime_create();
    nethernet_lan_dial_config config;
    dial_outcome outcome = {.closed = false, .reason = NETHERNET_CLOSE_LOCAL};

    nethernet_lan_dial_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:9", &config.server_address));
    config.server_network_id = 1;
    config.signaling_timeout_ms = 300;
    config.events.on_closed = on_closed;
    config.events.user = &outcome;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_dial(runtime, &config));

    for (int round = 0; round < 400 && !outcome.closed; round++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 10));
    }

    TEST_ASSERT_TRUE(outcome.closed);
    nethernet_runtime_destroy(runtime);
}

static void test_lan_scan_draws_its_network_id(void)
{
    nethernet_runtime *const runtime = runtime_create();
    nethernet_lan_scan_config config;
    bool done = false;

    nethernet_lan_scan_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("127.0.0.1:9", &config.broadcast_address));
    config.duration_ms = 100;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_scan(runtime, &config, on_scan_server, on_scan_done, &done));

    for (int round = 0; round < 200 && !done; round++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 10));
    }

    TEST_ASSERT_TRUE(done);
    nethernet_runtime_destroy(runtime);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_endpoint_dial_draws_its_network_id);
    RUN_TEST(test_lan_dial_draws_its_identifiers);
    RUN_TEST(test_lan_scan_draws_its_network_id);

    return UNITY_END();
}
