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
 * @file test_listener_offers.c
 * @brief Tests of the HTTP side of a listener: offers past the rates are refused before they cost anything.
 */

#include <string.h>

#include "nethernet/listener.h"
#include "nethernet/runtime.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "web/http/http_client.h"
#include "unity.h"

enum { offer_limit = 16 };

/* Answers received, by status code. */
typedef struct answer_count {
    int total;
    int malformed;
    int refused;
    int described;
    char body[2048];
} answer_count;

static nethernet_runtime *runtime;
static nethernet_listener *listener;
static nethernet_listener_config config;
static uint8_t identity_key[NETHERNET_IDENTITY_KEY_SIZE];
static answer_count answers;
static bool ready;
static bool closed;

static void on_ready(nethernet_listener *ready_listener, const nethernet_status status, void *user)
{
    (void)ready_listener;
    (void)user;
    ready = status == NETHERNET_STATUS_OK;
}

static bool on_join(nethernet_listener *join_listener, const nethernet_join_request *request,
                    nethernet_session_events *out_events, void *user)
{
    (void)join_listener;
    (void)request;
    (void)out_events;
    (void)user;

    return false;
}

static void on_listener_closed(nethernet_listener *closed_listener, void *user)
{
    (void)closed_listener;
    (void)user;
    closed = true;
}

static void on_answer(void *context, const nethernet_status status, const nethernet_http_message *response)
{
    (void)context;
    answers.total++;

    if (status == NETHERNET_STATUS_OK && response != NULL) {
        answers.malformed += response->status == 400 ? 1 : 0;
        answers.refused += response->status == 429 ? 1 : 0;

        if (response->status == 200 && response->body_size < sizeof(answers.body)) {
            memcpy(answers.body, response->body, response->body_size);
            answers.body[response->body_size] = '\0';
            answers.described++;
        }
    }
}

static void poll_until(const bool *flag)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;

    while (!*flag && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_TRUE(*flag);
}

static void start_listener(void)
{
    const nethernet_listener_events events = {
        .on_ready = on_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_listener_create(runtime, &config, &events, &listener));
    poll_until(&ready);
}

/* Sends the same request several times at once and waits for the answers. */
static void send_requests(const char *method, const char *target, const char *body, const int count)
{
    const nethernet_http_request_setup setup = {
        .remote = nethernet_listener_endpoint_address(listener),
        .host = "localhost",
        .tls = NULL,
        .method = method,
        .target = target,
        .content_type = "application/sdp",
        .body = body,
        .body_size = strlen(body),
        .response_limit = 4096,
        .timeout_ms = 5000,
        .headers = NULL,
    };
    nethernet_http_request *pending[offer_limit];
    TEST_ASSERT_TRUE(count <= offer_limit);

    for (int index = 0; index < count; ++index) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_http_request_start(nethernet_runtime_worker_at(runtime, 0),
                                                           nethernet_runtime_allocator(runtime), &setup, on_answer,
                                                           NULL, &pending[index]));
    }

    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 10000;

    while (answers.total < count && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }

    TEST_ASSERT_EQUAL_INT(count, answers.total);
}

/* Posts offers that are no SDP at the same time: an admitted one gets 400. */
static void post_offers(const int count)
{
    send_requests("POST", "/v1/join/7", "no offer", count);
}

void setUp(void)
{
    nethernet_runtime_config runtime_config;
    nethernet_runtime_config_init(&runtime_config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&runtime_config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_identity_key_generate(identity_key));
    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};
    nethernet_listener_config_init(&config);
    config.session_address = loopback;
    config.endpoint_address = loopback;
    config.identity_key = identity_key;
    config.download_service_keys = false;
    memset(&answers, 0, sizeof(answers));
    listener = NULL;
    ready = false;
    closed = false;
}

void tearDown(void)
{
    if (listener != NULL) {
        nethernet_listener_close(listener);
        poll_until(&closed);
    }

    nethernet_runtime_destroy(runtime);
}

static void test_the_default_rate_refuses_the_burst_of_one_address(void)
{
    start_listener();
    post_offers(12);
    /* A slow machine gives back an offer or two while the burst is on its way. */
    TEST_ASSERT_TRUE(answers.malformed >= 5);
    TEST_ASSERT_TRUE(answers.refused >= 1);
    TEST_ASSERT_EQUAL_INT(12, answers.malformed + answers.refused);
}

static void test_the_total_limits_all_addresses(void)
{
    config.offer_rate_per_address = 0;
    config.offer_rate_total = 3;
    start_listener();
    post_offers(8);
    TEST_ASSERT_TRUE(answers.malformed >= 3);
    TEST_ASSERT_TRUE(answers.refused >= 1);
    TEST_ASSERT_EQUAL_INT(8, answers.malformed + answers.refused);
}

static void test_rates_of_zero_refuse_nothing(void)
{
    config.offer_rate_per_address = 0;
    config.offer_rate_total = 0;
    start_listener();
    post_offers(offer_limit);
    TEST_ASSERT_EQUAL_INT(offer_limit, answers.malformed);
}

/* The game adds its version, protocol and platform as a query. */
static void test_the_query_of_the_game_is_ignored(void)
{
    start_listener();
    send_requests("GET", "/v1/join?version=1.26.71&protocol=2259&platform=8&id=7", "", 1);
    TEST_ASSERT_EQUAL_INT(1, answers.described);
    TEST_ASSERT_NOT_NULL(strstr(answers.body, "\"name\":"));
    TEST_ASSERT_NOT_NULL(strstr(answers.body, "\"selfSignedAuth\":true"));
    TEST_ASSERT_NOT_NULL(strstr(answers.body, "\"transportLayer\":2"));

    memset(&answers, 0, sizeof(answers));
    send_requests("POST", "/v1/join/7?version=1.26.71", "no offer", 1);
    TEST_ASSERT_EQUAL_INT(1, answers.malformed);
}

static nethernet_status create_refused(void)
{
    const nethernet_listener_events events = {
        .on_ready = on_ready,
        .on_join = on_join,
        .on_closed = on_listener_closed,
        .user = NULL,
    };

    return nethernet_listener_create(runtime, &config, &events, &listener);
}

static void test_service_documents_must_come_over_https(void)
{
    config.download_service_keys = true;
    config.service_discovery_url = "http://service.example/discovery";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, create_refused());

    config.service_discovery_url = "https://service.example/discovery";
    config.service_issuer = "http://service.example/";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, create_refused());
    TEST_ASSERT_NULL(listener);
}

/* Every worker binds the port after that of the one before it. */
static void test_ports_of_all_workers_must_exist(void)
{
    nethernet_runtime_destroy(runtime);
    nethernet_runtime_config runtime_config;
    nethernet_runtime_config_init(&runtime_config);
    runtime_config.worker_count = 2;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&runtime_config, &runtime));
    config.session_address.port = 65535;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, create_refused());
    TEST_ASSERT_NULL(listener);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_default_rate_refuses_the_burst_of_one_address);

    RUN_TEST(test_the_total_limits_all_addresses);
    RUN_TEST(test_rates_of_zero_refuse_nothing);
    RUN_TEST(test_the_query_of_the_game_is_ignored);
    RUN_TEST(test_service_documents_must_come_over_https);
    RUN_TEST(test_ports_of_all_workers_must_exist);

    return UNITY_END();
}
