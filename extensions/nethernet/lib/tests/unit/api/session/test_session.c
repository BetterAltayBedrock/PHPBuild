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
 * @file test_session.c
 * @brief Tests of two sessions over loopback UDP on a runtime driven by nethernet_runtime_poll().
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/runtime.h"
#include "api/session/session_control.h"
#include "core/concurrency/thread/thread.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "unity.h"

typedef struct side {
    nethernet_session_credentials *credentials;
    nethernet_session_port *port;
    nethernet_session *session;
    int open_count;
    int closed_count;
    int writable_count;
    int observed_count;
    nethernet_close_reason reason;
    size_t message_count;
    size_t reliable_bytes;
    size_t unreliable_count;
    uint32_t last_number;
} side;

static nethernet_runtime *runtime;
static nethernet_worker *worker;
static side sides[2];
static uint64_t baseline_memory;

static void on_open(nethernet_session *session, void *user)
{
    (void)session;
    ((side *)user)->open_count++;
}

static void on_message(nethernet_session *session, const nethernet_channel channel, const uint8_t *data,
                       const size_t size, void *user)
{
    (void)session;
    side *self = user;
    self->message_count++;

    if (channel == NETHERNET_CHANNEL_RELIABLE) {
        self->reliable_bytes += size;

        if (size >= 4) {
            memcpy(&self->last_number, data, 4);
        }
    } else {
        self->unreliable_count++;
    }
}

static void on_writable(nethernet_session *session, void *user)
{
    (void)session;
    ((side *)user)->writable_count++;
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    (void)session;
    side *self = user;
    self->closed_count++;
    self->reason = reason;
}

static void observed(void *context, nethernet_session *session, const nethernet_close_reason reason)
{
    (void)session;
    (void)reason;
    ((side *)context)->observed_count++;
}

enum { wait_limit_ms = 30000 };

static uint64_t deadline_after(const uint64_t duration_ms)
{
    return nethernet_monotonic_clock_now_ms() + duration_ms;
}

static bool before(const uint64_t deadline)
{
    return nethernet_monotonic_clock_now_ms() < deadline;
}

static void poll_for(const int rounds)
{
    for (int round = 0; round < rounds; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 2));
    }
}

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    worker = nethernet_runtime_worker_at(runtime, 0);
    poll_for(1);
    nethernet_runtime_metrics metrics;
    nethernet_runtime_read_metrics(runtime, &metrics);
    baseline_memory = metrics.memory_in_use_bytes;
    memset(sides, 0, sizeof(sides));
    const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                        .ip = {127, 0, 0, 1}};

    for (int index = 0; index < 2; ++index) {
        side *self = &sides[index];
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_session_credentials_create(nethernet_runtime_allocator(runtime),
                                                                   &self->credentials));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_session_port_open(worker, nethernet_runtime_allocator(runtime), &loopback, NULL,
                                                          0, &self->port));
        nethernet_session_events events = {
            .on_open = on_open,
            .on_message = on_message,
            .on_writable = on_writable,
            .on_closed = on_closed,
            .user = self,
        };
        nethernet_session_setup setup = {
            .port = self->port,
            .credentials = self->credentials,
            .offerer = index == 0,
            .form = NETHERNET_SIGNALING_LAN,
            .network_id = index == 0 ? "server-id" : "client-id",
            .limits = NULL,
            .events = &events,
            .observer = {.on_closed = observed, .context = self},
            .relay_only = false,
        };
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_session_create(&setup, &self->session));
        nethernet_session_retain(self->session);
    }
}

void tearDown(void)
{
    for (int index = 0; index < 2; ++index) {
        nethernet_session_release(sides[index].session);
        nethernet_session_port_release(sides[index].port);
        nethernet_session_credentials_release(sides[index].credentials);
    }

    poll_for(5);
    nethernet_runtime_metrics metrics;
    nethernet_runtime_read_metrics(runtime, &metrics);
    TEST_ASSERT_EQUAL_UINT64(baseline_memory, metrics.memory_in_use_bytes);
    nethernet_runtime_destroy(runtime);
}

static void negotiate(void)
{
    static char offer[4096];
    static char answer[4096];
    size_t size = 0;
    const nethernet_session_description plain = {.identity = NULL, .trickle = false};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_describe(sides[0].session, &plain, offer, sizeof(offer), &size));
    TEST_ASSERT_NOT_NULL(strstr(offer, "127.0.0.1"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_session_apply_remote(sides[1].session, offer, size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_describe(sides[1].session, &plain, answer, sizeof(answer), &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_session_apply_remote(sides[0].session, answer, size));
}

static void wait_open(void)
{
    for (const uint64_t deadline = deadline_after(wait_limit_ms);
         before(deadline) && (sides[0].open_count == 0 || sides[1].open_count == 0);) {
        poll_for(1);
    }

    TEST_ASSERT_EQUAL_INT(1, sides[0].open_count);
    TEST_ASSERT_EQUAL_INT(1, sides[1].open_count);
}

typedef struct sender_job {
    nethernet_session *session;
    uint32_t count;
    uint32_t sent;
} sender_job;

static void sender_entry(void *argument)
{
    sender_job *job = argument;
    static uint8_t payload[3000];

    for (uint32_t number = 1; number <= job->count; ++number) {
        memcpy(payload, &number, sizeof(number));

        if (nethernet_session_send(job->session, NETHERNET_CHANNEL_RELIABLE, payload, sizeof(payload)) ==
            NETHERNET_STATUS_OK) {
            ++job->sent;
        }
    }
}

static void test_sessions_open_exchange_and_close(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED,
                          nethernet_session_send(sides[0].session, NETHERNET_CHANNEL_RELIABLE, "x", 1));
    negotiate();
    wait_open();
    TEST_ASSERT_EQUAL_INT(NETHERNET_SIGNALING_LAN, nethernet_session_form(sides[0].session));
    TEST_ASSERT_EQUAL_STRING("server-id", nethernet_session_network_id(sides[0].session));
    const nethernet_address remote = nethernet_session_remote_address(sides[0].session);
    TEST_ASSERT_TRUE(nethernet_address_equal(&remote, nethernet_session_port_local_address(sides[1].port)));

    static uint8_t large[300000];
    const uint32_t number = 77;
    memcpy(large, &number, sizeof(number));
    const nethernet_bytes parts[2] = {{.data = large, .size = 100000}, {.data = large + 100000, .size = 200000}};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_send_parts(sides[0].session, NETHERNET_CHANNEL_RELIABLE, parts, 2));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_session_send(sides[1].session, NETHERNET_CHANNEL_UNRELIABLE, "ping", 4));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE,
                          nethernet_session_send(sides[1].session, NETHERNET_CHANNEL_UNRELIABLE, large, 262144));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_session_send_parts(sides[1].session, NETHERNET_CHANNEL_RELIABLE, NULL, 1));

    sender_job job = {.session = sides[1].session, .count = 200, .sent = 0};
    nethernet_thread *thread = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_thread_start(nethernet_runtime_allocator(runtime), "sender", sender_entry, &job,
                                                 &thread));

    for (const uint64_t deadline = deadline_after(wait_limit_ms);
         before(deadline) &&
         (sides[1].reliable_bytes < 300000 || sides[0].reliable_bytes < job.sent * 3000u || job.sent == 0);) {
        poll_for(1);
    }

    nethernet_thread_join(thread);
    poll_for(200);
    TEST_ASSERT_EQUAL_UINT32(200, job.sent);
    TEST_ASSERT_EQUAL_size_t(300000, sides[1].reliable_bytes);
    TEST_ASSERT_EQUAL_UINT32(77, sides[1].last_number);
    TEST_ASSERT_EQUAL_size_t(1, sides[0].unreliable_count);
    TEST_ASSERT_EQUAL_size_t(200u * 3000u, sides[0].reliable_bytes);
    TEST_ASSERT_EQUAL_UINT32(200, sides[0].last_number);

    nethernet_session_metrics metrics;
    nethernet_session_read_metrics(sides[0].session, &metrics);
    TEST_ASSERT_EQUAL_UINT64(201, metrics.messages_received);

    nethernet_session_close(sides[0].session);
    nethernet_session_close(sides[0].session);

    for (const uint64_t deadline = deadline_after(wait_limit_ms);
         before(deadline) && (sides[0].closed_count == 0 || sides[1].closed_count == 0);) {
        poll_for(1);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_LOCAL, sides[0].reason);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_REMOTE, sides[1].reason);
    TEST_ASSERT_EQUAL_INT(1, sides[0].observed_count);
    TEST_ASSERT_TRUE(nethernet_session_is_closed(sides[1].session));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED,
                          nethernet_session_send(sides[1].session, NETHERNET_CHANNEL_RELIABLE, "x", 1));
}

static void test_send_queue_limit_reports_writable(void)
{
    negotiate();
    wait_open();
    static uint8_t chunk[256 * 1024];
    int accepted = 0;

    while (nethernet_session_send(sides[0].session, NETHERNET_CHANNEL_RELIABLE, chunk, sizeof(chunk)) ==
           NETHERNET_STATUS_OK) {
        ++accepted;
    }

    TEST_ASSERT_EQUAL_INT(15, accepted);

    for (const uint64_t deadline = deadline_after(wait_limit_ms); before(deadline) && sides[0].writable_count == 0;) {
        poll_for(1);
    }

    TEST_ASSERT_EQUAL_INT(1, sides[0].writable_count);
    nethernet_session_fail(sides[1].session, NETHERNET_CLOSE_PROTOCOL_VIOLATION);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_PROTOCOL_VIOLATION, sides[1].reason);

    for (const uint64_t deadline = deadline_after(wait_limit_ms); before(deadline) && sides[0].closed_count == 0;) {
        poll_for(1);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_REMOTE, sides[0].reason);
}

static void test_close_before_negotiation(void)
{
    nethernet_session_close(sides[0].session);
    TEST_ASSERT_EQUAL_INT(1, sides[0].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_LOCAL, sides[0].reason);
    nethernet_session_fail(sides[1].session, NETHERNET_CLOSE_SIGNALING_FAILED);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_SIGNALING_FAILED, sides[1].reason);
    poll_for(3);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_session_port_endpoint_count(sides[0].port));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sessions_open_exchange_and_close);
    RUN_TEST(test_send_queue_limit_reports_writable);
    RUN_TEST(test_close_before_negotiation);

    return UNITY_END();
}
