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
 * @file thread_unix.c
 * @brief POSIX variant of the thread object.
 */

#define _GNU_SOURCE

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "core/concurrency/thread/thread_os.h"

static void *thread_unix_trampoline(void *argument)
{
    nethernet_thread *thread = argument;

    if (thread->name[0] != '\0') {
        pthread_setname_np(pthread_self(), thread->name);
    }

    thread->entry(thread->argument);

    return NULL;
}

nethernet_status nethernet_thread_os_start(nethernet_thread *thread)
{
    pthread_t handle;

    if (pthread_create(&handle, NULL, thread_unix_trampoline, thread) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    thread->native_handle = (uint64_t)handle;

    return NETHERNET_STATUS_OK;
}

void nethernet_thread_os_join(nethernet_thread *thread)
{
    pthread_join((pthread_t)thread->native_handle, NULL);
}

uint64_t nethernet_thread_os_current_id(void)
{
    return (uint64_t)syscall(SYS_gettid);
}

void nethernet_thread_os_sleep_ms(const uint32_t milliseconds)
{
    if (milliseconds == 0) {
        (void)sched_yield();

        return;
    }

    struct timespec remaining = {
        .tv_sec = (time_t)(milliseconds / 1000U),
        .tv_nsec = (long)(milliseconds % 1000U) * 1000000L,
    };

    int result = 0;

    /* A signal ends the pause early; it continues with the time left. */
    do {
        result = nanosleep(&remaining, &remaining);
    } while (result != 0 && errno == EINTR);
}
