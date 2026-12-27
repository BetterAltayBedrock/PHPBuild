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
 * @file test_http_exchange.c
 * @brief Tests of the HTTP server and client over loopback, plain and with TLS.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "nethernet/runtime.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "web/http/http_client.h"
#include "web/http/http_fetch.h"
#include "web/http/http_server.h"
#include "counting_allocator.h"
#include "test_certificates.h"
#include "test_reset_connection.h"
#include "unity.h"

typedef struct outcome {
    bool done;
    nethernet_status status;
    uint16_t code;
    char body[256];
    size_t body_size;
} outcome;

static counting_allocator counter;
static nethernet_allocator provider;
static nethernet_runtime *runtime;
static nethernet_worker *worker;
static const nethernet_allocator *allocator;
static nethernet_http_server *server;
static nethernet_http_exchange *held;
static nethernet_http_exchange *held_before;
static size_t connections_per_address;
static nethernet_tls_profile *server_tls;
static nethernet_tls_profile *client_tls;

static void handle(void *context, nethernet_http_exchange *exchange, const nethernet_http_message *request)
{
    (void)context;

    if (nethernet_text_view_equals(request->target, "/later")) {
        held_before = held;
        held = exchange;

        return;
    }

    if (!nethernet_text_view_equals(request->target, "/echo")) {
        nethernet_http_exchange_respond(exchange, 404, NULL, NULL, 0);

        return;
    }

    nethernet_http_exchange_respond(exchange, 200, "text/plain", request->body, request->body_size);
}

static void on_response(void *context, const nethernet_status status, const nethernet_http_message *response)
{
    outcome *result = context;
    result->done = true;
    result->status = status;

    if (response != NULL) {
        result->code = response->status;
        result->body_size = response->body_size;
        memcpy(result->body, response->body, response->body_size);
    }
}

static void wait_for(const outcome *result)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;

    while (!result->done && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_TRUE(result->done);
}

void setUp(void)
{
    nethernet_runtime_config config;
    counting_allocator_reset(&counter);
    provider = counting_allocator_interface(&counter);
    nethernet_runtime_config_init(&config);
    config.allocator = &provider;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    worker = nethernet_runtime_worker_at(runtime, 0);
    allocator = nethernet_runtime_allocator(runtime);
    held = NULL;
    held_before = NULL;
    connections_per_address = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_profile_create_server(allocator, test_server_certificate_pem,
                                                              strlen(test_server_certificate_pem), test_server_key_pem,
                                                              strlen(test_server_key_pem), &server_tls));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_profile_create_client(allocator, test_authority_pem, strlen(test_authority_pem),
                                                              &client_tls));
}

void tearDown(void)
{
    nethernet_http_server_close(server);

    for (int round = 0; round < 10; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 1));
    }

    nethernet_tls_profile_destroy(server_tls);
    nethernet_tls_profile_destroy(client_tls);
    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

static void open_server(const nethernet_tls_profile *tls, const uint32_t timeout_ms)
{
    const nethernet_http_server_config config = {
        .bind_address = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}},
        .tls = tls,
        .request_limit = 4096,
        .request_timeout_ms = timeout_ms,
        .connection_limit = 8,
        .connections_per_address = connections_per_address,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_server_open(worker, allocator, &config, handle, NULL, &server));
}

static void request(const char *target, const char *body, const nethernet_tls_profile *tls, const uint32_t timeout_ms,
                    outcome *result)
{
    const nethernet_http_request_setup setup = {
        .remote = nethernet_http_server_local_address(server),
        .host = "localhost",
        .tls = tls,
        .method = "POST",
        .target = target,
        .content_type = "text/plain",
        .body = body,
        .body_size = strlen(body),
        .response_limit = 4096,
        .timeout_ms = timeout_ms,
        .headers = NULL,
    };
    nethernet_http_request *pending = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_request_start(worker, allocator, &setup, on_response, result, &pending));
}

static void test_plain_requests_and_deferred_answers(void)
{
    open_server(NULL, 5000);
    outcome echo = {false};
    request("/echo", "ping", NULL, 5000, &echo);
    wait_for(&echo);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, echo.status);
    TEST_ASSERT_EQUAL_UINT16(200, echo.code);
    TEST_ASSERT_EQUAL_MEMORY("ping", echo.body, 4);

    outcome missing = {false};
    request("/nothing", "", NULL, 5000, &missing);
    wait_for(&missing);
    TEST_ASSERT_EQUAL_UINT16(404, missing.code);

    outcome later = {false};
    request("/later", "x", NULL, 5000, &later);

    for (const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         held == NULL && nethernet_monotonic_clock_now_ms() < deadline;) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_FALSE(later.done);
    nethernet_http_exchange_respond(held, 200, "application/json", "{}", 2);
    wait_for(&later);
    TEST_ASSERT_EQUAL_size_t(2, later.body_size);
}

/* Requests that wait for their answer count too. */
static void test_one_address_cannot_take_every_connection(void)
{
    connections_per_address = 2;
    open_server(NULL, 5000);
    outcome first = {false};
    outcome second = {false};
    request("/later", "x", NULL, 5000, &first);
    request("/later", "x", NULL, 5000, &second);

    for (const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         held_before == NULL && nethernet_monotonic_clock_now_ms() < deadline;) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_NOT_NULL(held_before);
    outcome refused = {false};
    request("/echo", "x", NULL, 5000, &refused);
    wait_for(&refused);
    TEST_ASSERT_NOT_EQUAL(NETHERNET_STATUS_OK, refused.status);

    nethernet_http_exchange_respond(held_before, 200, NULL, NULL, 0);
    outcome served = {false};
    request("/echo", "y", NULL, 5000, &served);
    wait_for(&served);
    TEST_ASSERT_EQUAL_UINT16(200, served.code);

    nethernet_http_exchange_respond(held, 200, NULL, NULL, 0);
    wait_for(&first);
    wait_for(&second);
    TEST_ASSERT_EQUAL_UINT16(200, first.code);
    TEST_ASSERT_EQUAL_UINT16(200, second.code);
}

static void test_tls_requests(void)
{
    open_server(server_tls, 5000);
    outcome echo = {false};
    request("/echo", "secure", client_tls, 5000, &echo);
    wait_for(&echo);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, echo.status);
    TEST_ASSERT_EQUAL_MEMORY("secure", echo.body, 6);

    outcome plain = {false};
    request("/echo", "x", NULL, 2000, &plain);
    wait_for(&plain);
    TEST_ASSERT_NOT_EQUAL(NETHERNET_STATUS_OK, plain.status);
}

static void test_timeouts_on_both_sides(void)
{
    open_server(NULL, 5000);
    outcome late = {false};
    request("/later", "x", NULL, 150, &late);
    wait_for(&late);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_TIMED_OUT, late.status);
    nethernet_http_exchange_respond(held, 200, NULL, NULL, 0);

    nethernet_http_server_close(server);
    open_server(NULL, 100);
    const nethernet_http_request_setup setup = {
        .remote = nethernet_http_server_local_address(server),
        .host = "localhost",
        .tls = NULL,
        .method = "POST",
        .target = "/echo",
        .content_type = "text/plain",
        .body = "x",
        .body_size = 1,
        .response_limit = 4096,
        .timeout_ms = 5000,
        .headers = NULL,
    };
    outcome slow = {false};
    nethernet_http_request *pending = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_request_start(worker, allocator, &setup, on_response, &slow, &pending));
    wait_for(&slow);
    TEST_ASSERT_EQUAL_UINT16(200, slow.code);

    outcome cancelled = {false};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_request_start(worker, allocator, &setup, on_response, &cancelled, &pending));
    nethernet_http_request_cancel(pending);

    for (int round = 0; round < 20; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 2));
    }

    TEST_ASSERT_FALSE(cancelled.done);
}

static void fetch(const char *url, const char *body, const nethernet_tls_profile *tls, outcome *result,
                  nethernet_http_fetch **out_fetch)
{
    const nethernet_http_fetch_setup setup = {
        .url = url,
        .method = "POST",
        .content_type = "text/plain",
        .body = body,
        .body_size = strlen(body),
        .headers = "X-Probe: 1\r\n",
        .tls = tls,
        .response_limit = 4096,
        .timeout_ms = 5000,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_http_fetch_start(nethernet_runtime_name_resolver(runtime), worker, allocator,
                                                     &setup, on_response, result, out_fetch));
}

static void test_fetch_resolves_and_connects(void)
{
    open_server(server_tls, 5000);
    char url[128];
    const nethernet_address local = nethernet_http_server_local_address(server);
    snprintf(url, sizeof(url), "https://localhost:%u/echo#part", local.port);
    nethernet_http_fetch *pending = NULL;
    outcome secure = {false};
    fetch(url, "fetched", client_tls, &secure, &pending);
    TEST_ASSERT_FALSE(secure.done);
    wait_for(&secure);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, secure.status);
    TEST_ASSERT_EQUAL_UINT16(200, secure.code);
    TEST_ASSERT_EQUAL_MEMORY("fetched", secure.body, 7);

    snprintf(url, sizeof(url), "https://127.0.0.1:%u/echo", local.port);
    outcome by_address = {false};
    fetch(url, "literal", client_tls, &by_address, &pending);
    wait_for(&by_address);
    TEST_ASSERT_EQUAL_UINT16(200, by_address.code);

    outcome refused = {false};
    fetch("http://127.0.0.1:1/", "x", NULL, &refused, &pending);
    wait_for(&refused);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CONNECTION_REFUSED, refused.status);

    outcome cancelled = {false};
    fetch(url, "x", client_tls, &cancelled, &pending);
    nethernet_http_fetch_cancel(pending);

    for (int round = 0; round < 20; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 2));
    }

    TEST_ASSERT_FALSE(cancelled.done);

    nethernet_http_fetch_setup setup = {
        .url = "https://localhost/",
        .method = NULL,
        .content_type = NULL,
        .body = NULL,
        .body_size = 0,
        .headers = NULL,
        .tls = NULL,
        .response_limit = 4096,
        .timeout_ms = 1000,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_http_fetch_start(nethernet_runtime_name_resolver(runtime), worker, allocator,
                                                     &setup, on_response, &cancelled, &pending));
    setup.url = "ftp://localhost/";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_http_fetch_start(nethernet_runtime_name_resolver(runtime), worker, allocator,
                                                     &setup, on_response, &cancelled, &pending));
}

static void expect_reset_connections_released(const nethernet_tls_profile *tls)
{
    open_server(tls, 60000);

    for (int round = 0; round < 10; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 1));
    }

    const size_t blocks_before = counter.live_blocks;
    const size_t allocations_before = counter.total_allocations;
    const nethernet_address local = nethernet_http_server_local_address(server);

    for (int index = 0; index < 4; ++index) {
        TEST_ASSERT_TRUE(test_reset_connection(&local));
    }

    /* The exchanges must end with their connections, long before the request timeout would end them. */
    for (const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 3000;
         (counter.total_allocations == allocations_before || counter.live_blocks != blocks_before) &&
         nethernet_monotonic_clock_now_ms() < deadline;) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_GREATER_THAN_size_t(allocations_before, counter.total_allocations);
    TEST_ASSERT_EQUAL_size_t(blocks_before, counter.live_blocks);
}

static void test_connection_reset_before_the_accept_ends_its_exchange(void)
{
    expect_reset_connections_released(NULL);
}

static void test_tls_connection_reset_before_the_accept_ends_its_exchange(void)
{
    expect_reset_connections_released(server_tls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_plain_requests_and_deferred_answers);
    RUN_TEST(test_one_address_cannot_take_every_connection);
    RUN_TEST(test_tls_requests);
    RUN_TEST(test_timeouts_on_both_sides);
    RUN_TEST(test_fetch_resolves_and_connects);
    RUN_TEST(test_connection_reset_before_the_accept_ends_its_exchange);
    RUN_TEST(test_tls_connection_reset_before_the_accept_ends_its_exchange);

    return UNITY_END();
}
