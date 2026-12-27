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
 * @file test_watch_unix.c
 * @brief Tests of watches on Linux: pipes, sockets and regular files.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#include "nethernet/runtime.h"
#include "nethernet/watch.h"
#include "counting_allocator.h"
#include "unity.h"

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_runtime *runtime;

typedef struct watch_probe {
    uint32_t calls;         /**< Calls of the function. */
    uint32_t last_ready;    /**< Readiness of the last call. */
    bool destroy;           /**< The function destroys the watch. */
    nethernet_watch *watch; /**< Watch of the probe. */
    nethernet_watch *other; /**< Watch the function destroys as well. */
} watch_probe;

static void probe_ready(nethernet_watch *watch, const uint32_t ready, void *user)
{
    watch_probe *const probe = user;

    probe->calls++;
    probe->last_ready = ready;

    if (probe->other != NULL) {
        nethernet_watch_destroy(probe->other);
        probe->other = NULL;
    }

    if (probe->destroy) {
        nethernet_watch_destroy(watch);
        probe->watch = NULL;
    }
}

void setUp(void)
{
    nethernet_runtime_config config;

    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    nethernet_runtime_config_init(&config);
    config.allocator = &allocator;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
}

void tearDown(void)
{
    nethernet_runtime_destroy(runtime);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void make_pipe(int ends[2])
{
    TEST_ASSERT_EQUAL_INT(0, pipe2(ends, O_NONBLOCK | O_CLOEXEC));
}

static void test_pipe_readiness_is_level_triggered(void)
{
    int ends[2];
    watch_probe probe = {0};

    make_pipe(ends);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_watch_create(runtime, (nethernet_os_handle)ends[0], probe_ready, &probe,
                                                 &probe.watch));
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_watch_interest(probe.watch));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_watch_set(probe.watch, NETHERNET_WATCH_READABLE));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 10));
    TEST_ASSERT_EQUAL_UINT32(0, probe.calls);

    TEST_ASSERT_EQUAL_INT(1, (int)write(ends[1], "x", 1));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 100));
    TEST_ASSERT_EQUAL_UINT32(1, probe.calls);
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_WATCH_READABLE, probe.last_ready);

    /* Unread data keeps the descriptor ready. */
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 100));
    TEST_ASSERT_EQUAL_UINT32(2, probe.calls);

    /* Paused, then resumed. */
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_watch_set(probe.watch, 0));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 10));
    TEST_ASSERT_EQUAL_UINT32(2, probe.calls);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_watch_set(probe.watch, NETHERNET_WATCH_READABLE));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 100));
    TEST_ASSERT_EQUAL_UINT32(3, probe.calls);

    char byte = 0;

    TEST_ASSERT_EQUAL_INT(1, (int)read(ends[0], &byte, 1));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 10));
    TEST_ASSERT_EQUAL_UINT32(3, probe.calls);

    /* The end of the stream is readiness too. */
    close(ends[1]);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 100));
    TEST_ASSERT_EQUAL_UINT32(4, probe.calls);
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_WATCH_READABLE, probe.last_ready);

    nethernet_watch_destroy(probe.watch);
    close(ends[0]);
}

static void test_socket_reports_writability(void)
{
    int pair[2];
    watch_probe probe = {0};

    TEST_ASSERT_EQUAL_INT(0, socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, pair));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_watch_create(runtime, (nethernet_os_handle)pair[0], probe_ready, &probe,
                                                 &probe.watch));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_watch_set(probe.watch, NETHERNET_WATCH_READABLE | NETHERNET_WATCH_WRITABLE));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 100));
    TEST_ASSERT_EQUAL_UINT32(1, probe.calls);
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_WATCH_WRITABLE, probe.last_ready);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_watch_set(probe.watch, 0x10u));

    probe.destroy = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 100));
    TEST_ASSERT_NULL(probe.watch);
    close(pair[0]);
    close(pair[1]);
}

static void test_watch_destroyed_by_another_in_the_same_round(void)
{
    int first[2];
    int second[2];
    watch_probe one = {0};
    watch_probe two = {0};

    make_pipe(first);
    make_pipe(second);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_watch_create(runtime, (nethernet_os_handle)first[0], probe_ready, &one,
                                                 &one.watch));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_watch_create(runtime, (nethernet_os_handle)second[0], probe_ready, &two,
                                                 &two.watch));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_watch_set(one.watch, NETHERNET_WATCH_READABLE));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_watch_set(two.watch, NETHERNET_WATCH_READABLE));
    one.other = two.watch;
    two.other = one.watch;
    TEST_ASSERT_EQUAL_INT(1, (int)write(first[1], "x", 1));
    TEST_ASSERT_EQUAL_INT(1, (int)write(second[1], "x", 1));

    /* Whichever runs first destroys the other, whose event in the same batch must be ignored. */
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 100));
    TEST_ASSERT_EQUAL_UINT32(1, one.calls + two.calls);

    nethernet_watch_destroy(one.calls == 1 ? one.watch : two.watch);

    for (int index = 0; index < 2; index++) {
        close(first[index]);
        close(second[index]);
    }
}

static void test_regular_file_is_always_ready(void)
{
    char path[] = "/tmp/nethernet_watch_XXXXXX";
    const int fd = mkstemp(path);
    watch_probe probe = {0};

    TEST_ASSERT_TRUE(fd >= 0);
    unlink(path);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_watch_create(runtime, (nethernet_os_handle)fd, probe_ready, &probe, &probe.watch));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_watch_set(probe.watch, NETHERNET_WATCH_READABLE));

    for (int round = 0; round < 5 && probe.calls < 2; round++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 50));
    }

    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(2, probe.calls);
    TEST_ASSERT_EQUAL_UINT32(NETHERNET_WATCH_READABLE, probe.last_ready);

    const uint32_t calls = probe.calls;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_watch_set(probe.watch, 0));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 10));
    TEST_ASSERT_EQUAL_UINT32(calls, probe.calls);
    nethernet_watch_destroy(probe.watch);
    close(fd);
}

static void test_invalid_handles_are_refused(void)
{
    nethernet_watch *watch = NULL;
    watch_probe probe = {0};
    int ends[2];

    make_pipe(ends);
    close(ends[0]);
    close(ends[1]);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_watch_create(runtime, (nethernet_os_handle)ends[0], probe_ready, &probe, &watch));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_watch_set(watch, NETHERNET_WATCH_READABLE));
    TEST_ASSERT_EQUAL_UINT32(0, nethernet_watch_interest(watch));
    nethernet_watch_destroy(watch);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_watch_create(runtime, (nethernet_os_handle)UINT64_MAX, probe_ready, &probe,
                                                 &watch));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT, nethernet_watch_create(runtime, 0, NULL, &probe, &watch));
    nethernet_watch_destroy(NULL);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_pipe_readiness_is_level_triggered);
    RUN_TEST(test_socket_reports_writability);
    RUN_TEST(test_watch_destroyed_by_another_in_the_same_round);
    RUN_TEST(test_regular_file_is_always_ready);
    RUN_TEST(test_invalid_handles_are_refused);

    return UNITY_END();
}
