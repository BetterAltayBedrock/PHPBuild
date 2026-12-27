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
 * @file tcp_listener_unix.c
 * @brief Linux variant of the TCP listener: accept4 on an epoll readiness watch.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <errno.h>
#include <netinet/in.h>
#include <stdalign.h>
#include <stddef.h>
#include <sys/socket.h>
#include <unistd.h>

#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_unix.h"
#include "platform/net/tcp_listener/tcp_listener_os.h"
#include "platform/net/tcp_stream/tcp_stream_unix.h"

#define TCP_LISTENER_UNIX_ACCEPTS_PER_EVENT 64

struct nethernet_tcp_listener_os {
    int fd;
    nethernet_poll_watch watch;
    nethernet_tcp_listener *owner;
};

static void tcp_listener_unix_on_ready(nethernet_poll_watch *watch, uint32_t events)
{
    (void)events;
    nethernet_tcp_listener_os *os = NETHERNET_CONTAINER_OF(watch, nethernet_tcp_listener_os, watch);
    nethernet_tcp_listener *listener = os->owner;

    for (int index = 0; index < TCP_LISTENER_UNIX_ACCEPTS_PER_EVENT && !listener->closed; index++) {
        nethernet_socket_address remote;
        socklen_t length = (socklen_t)sizeof(remote.storage);
        int fd = accept4(os->fd, (struct sockaddr *)(void *)remote.storage, &length, SOCK_NONBLOCK | SOCK_CLOEXEC);

        if (fd < 0) {
            break;
        }

        remote.length = (uint32_t)length;
        nethernet_tcp_stream *stream = NULL;

        if (nethernet_tcp_stream_unix_adopt(listener->loop, fd, &remote, &stream) != NETHERNET_STATUS_OK) {
            close(fd);

            continue;
        }

        nethernet_tcp_listener_deliver(listener, stream);
    }
}

nethernet_status nethernet_tcp_listener_os_open(nethernet_tcp_listener *listener,
                                                const nethernet_socket_address *bind_address, uint32_t backlog)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(listener->loop);
    nethernet_tcp_listener_os *os = nethernet_allocate_zeroed(allocator, sizeof(*os),
                                                              alignof(nethernet_tcp_listener_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    int domain = listener->family == NETHERNET_ADDRESS_IPV6 ? AF_INET6 : AF_INET;
    os->fd = socket(domain, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP);
    os->owner = listener;
    os->watch.on_ready = tcp_listener_unix_on_ready;
    nethernet_status status = os->fd >= 0 ? NETHERNET_STATUS_OK : NETHERNET_STATUS_SYSTEM_FAILURE;
    int enabled = 1;
    int disabled = 0;

    if (status == NETHERNET_STATUS_OK) {
        setsockopt(os->fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));

        if (domain == AF_INET6) {
            setsockopt(os->fd, IPPROTO_IPV6, IPV6_V6ONLY, &disabled, sizeof(disabled));
        }

        if (bind(os->fd, (const struct sockaddr *)(const void *)bind_address->storage,
                 (socklen_t)bind_address->length) != 0) {
            status = nethernet_event_loop_unix_status_from_errno(errno);
        }
    }

    if (status == NETHERNET_STATUS_OK && listen(os->fd, backlog > 65535 ? 65535 : (int)backlog) != 0) {
        status = nethernet_event_loop_unix_status_from_errno(errno);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_event_loop_unix_watch(listener->loop, os->fd, NETHERNET_POLL_READABLE, &os->watch);
    }

    if (status != NETHERNET_STATUS_OK) {
        if (os->fd >= 0) {
            close(os->fd);
        }

        nethernet_release(allocator, os, sizeof(*os));

        return status;
    }

    listener->os = os;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tcp_listener_os_local_address(const nethernet_tcp_listener *listener,
                                                         nethernet_socket_address *out_address)
{
    socklen_t length = (socklen_t)sizeof(out_address->storage);

    if (getsockname(listener->os->fd, (struct sockaddr *)(void *)out_address->storage, &length) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    out_address->length = (uint32_t)length;

    return NETHERNET_STATUS_OK;
}

void nethernet_tcp_listener_os_close(nethernet_tcp_listener *listener)
{
    nethernet_event_loop_unix_unwatch(listener->loop, listener->os->fd);
    close(listener->os->fd);
    listener->os->fd = -1;
    nethernet_tcp_listener_retire(listener);
}

void nethernet_tcp_listener_os_free(nethernet_tcp_listener *listener)
{
    nethernet_release(nethernet_event_loop_allocator(listener->loop), listener->os, sizeof(*listener->os));
    listener->os = NULL;
}
