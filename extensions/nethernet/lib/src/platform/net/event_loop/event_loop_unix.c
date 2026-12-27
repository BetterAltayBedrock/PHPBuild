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
 * @file event_loop_unix.c
 * @brief Linux variant of the event loop, built on epoll and an eventfd for wake-ups.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdalign.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_os.h"
#include "platform/net/event_loop/event_loop_unix.h"

#define EVENT_LOOP_UNIX_BATCH 256

struct nethernet_event_loop_os {
    int epoll_fd;
    int wake_fd;
    nethernet_poll_watch wake_watch;
    struct epoll_event events[EVENT_LOOP_UNIX_BATCH];
};

static uint32_t event_loop_unix_to_epoll(uint32_t interest)
{
    uint32_t events = EPOLLRDHUP;

    if ((interest & NETHERNET_POLL_READABLE) != 0) {
        events |= EPOLLIN;
    }

    if ((interest & NETHERNET_POLL_WRITABLE) != 0) {
        events |= EPOLLOUT;
    }

    return events;
}

static uint32_t event_loop_unix_from_epoll(uint32_t events)
{
    uint32_t ready = 0;

    if ((events & EPOLLIN) != 0) {
        ready |= NETHERNET_POLL_READABLE;
    }

    if ((events & EPOLLOUT) != 0) {
        ready |= NETHERNET_POLL_WRITABLE;
    }

    if ((events & (EPOLLHUP | EPOLLRDHUP)) != 0) {
        ready |= NETHERNET_POLL_HANGUP;
    }

    if ((events & EPOLLERR) != 0) {
        ready |= NETHERNET_POLL_ERROR;
    }

    return ready;
}

static void event_loop_unix_drain_wake(nethernet_poll_watch *watch, uint32_t events)
{
    (void)events;
    nethernet_event_loop_os *os = NETHERNET_CONTAINER_OF(watch, nethernet_event_loop_os, wake_watch);
    uint64_t count = 0;

    while (read(os->wake_fd, &count, sizeof(count)) > 0) {
        /* Each read takes the whole counter; reading until it fails leaves the descriptor quiet. */
    }
}

nethernet_status nethernet_event_loop_os_create(nethernet_event_loop *loop)
{
    nethernet_event_loop_os *os = nethernet_allocate_zeroed(&loop->allocator, sizeof(*os),
                                                            alignof(nethernet_event_loop_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    os->wake_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    os->wake_watch.on_ready = event_loop_unix_drain_wake;
    loop->os = os;

    if (os->epoll_fd < 0 || os->wake_fd < 0 ||
        nethernet_event_loop_unix_watch(loop, os->wake_fd, NETHERNET_POLL_READABLE, &os->wake_watch) !=
        NETHERNET_STATUS_OK) {
        nethernet_event_loop_os_destroy(loop);

        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    return NETHERNET_STATUS_OK;
}

/* Closing a descriptor ends its operations at once; nothing stays in flight. */
void nethernet_event_loop_os_drain(nethernet_event_loop *loop)
{
    (void)loop;
}

void nethernet_event_loop_os_destroy(nethernet_event_loop *loop)
{
    nethernet_event_loop_os *os = loop->os;

    if (os->wake_fd >= 0) {
        close(os->wake_fd);
    }

    if (os->epoll_fd >= 0) {
        close(os->epoll_fd);
    }

    nethernet_release(&loop->allocator, os, sizeof(*os));
    loop->os = NULL;
}

nethernet_status nethernet_event_loop_os_wait(nethernet_event_loop *loop, uint32_t timeout_ms)
{
    nethernet_event_loop_os *os = loop->os;
    int timeout = timeout_ms > INT_MAX ? INT_MAX : (int)timeout_ms;

    if (timeout_ms == NETHERNET_EVENT_LOOP_WAIT_FOREVER) {
        timeout = -1;
    }

    int count = epoll_wait(os->epoll_fd, os->events, EVENT_LOOP_UNIX_BATCH, timeout);

    if (count < 0) {
        return errno == EINTR ? NETHERNET_STATUS_OK : NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    for (int index = 0; index < count; index++) {
        nethernet_poll_watch *watch = os->events[index].data.ptr;
        watch->on_ready(watch, event_loop_unix_from_epoll(os->events[index].events));
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_event_loop_os_wake(nethernet_event_loop *loop)
{
    uint64_t one = 1;

    /* A full counter already guarantees a pending wake-up, so a failed write needs no handling. */
    ssize_t written = write(loop->os->wake_fd, &one, sizeof(one));
    (void)written;
}

nethernet_status nethernet_event_loop_unix_watch(nethernet_event_loop *loop, int fd, uint32_t interest,
                                                 nethernet_poll_watch *watch)
{
    struct epoll_event event = {.events = event_loop_unix_to_epoll(interest), .data.ptr = watch};

    return epoll_ctl(loop->os->epoll_fd, EPOLL_CTL_ADD, fd, &event) == 0 ? NETHERNET_STATUS_OK
                                                                         : NETHERNET_STATUS_SYSTEM_FAILURE;
}

nethernet_status nethernet_event_loop_unix_modify(nethernet_event_loop *loop, int fd, uint32_t interest,
                                                  nethernet_poll_watch *watch)
{
    struct epoll_event event = {.events = event_loop_unix_to_epoll(interest), .data.ptr = watch};

    return epoll_ctl(loop->os->epoll_fd, EPOLL_CTL_MOD, fd, &event) == 0 ? NETHERNET_STATUS_OK
                                                                         : NETHERNET_STATUS_SYSTEM_FAILURE;
}

void nethernet_event_loop_unix_unwatch(nethernet_event_loop *loop, int fd)
{
    struct epoll_event event = {0};
    epoll_ctl(loop->os->epoll_fd, EPOLL_CTL_DEL, fd, &event);
}

nethernet_status nethernet_event_loop_unix_status_from_errno(int error)
{
    switch (error) {
    case EAGAIN:
    case ENOBUFS:
        return NETHERNET_STATUS_WOULD_BLOCK;
    case EMSGSIZE:
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    case EADDRINUSE:
        return NETHERNET_STATUS_ADDRESS_IN_USE;
    case ECONNREFUSED:
        return NETHERNET_STATUS_CONNECTION_REFUSED;
    case ECONNRESET:
    case ECONNABORTED:
    case EPIPE:
        return NETHERNET_STATUS_CONNECTION_RESET;
    case ENETUNREACH:
    case EHOSTUNREACH:
        return NETHERNET_STATUS_UNREACHABLE;
    case ETIMEDOUT:
        return NETHERNET_STATUS_TIMED_OUT;
    case EINVAL:
    case EAFNOSUPPORT:
    case EADDRNOTAVAIL:
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    case ENOMEM:
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    default:
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }
}
