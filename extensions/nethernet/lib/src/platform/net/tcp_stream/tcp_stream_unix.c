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
 * @file tcp_stream_unix.c
 * @brief Linux variant of the TCP stream: non-blocking descriptor on an epoll readiness watch.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdalign.h>
#include <stddef.h>
#include <sys/socket.h>
#include <unistd.h>

#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_unix.h"
#include "platform/net/tcp_stream/tcp_stream_os.h"
#include "platform/net/tcp_stream/tcp_stream_unix.h"

#define TCP_STREAM_UNIX_READ_SIZE   16384
#define TCP_STREAM_UNIX_READ_ROUNDS 4

struct nethernet_tcp_stream_os {
    int fd;
    nethernet_poll_watch watch;
    nethernet_tcp_stream *owner;
    uint32_t interest;
    bool connected;
    int connect_error;
    uint8_t read_buffer[TCP_STREAM_UNIX_READ_SIZE];
};

static void tcp_stream_unix_set_interest(nethernet_tcp_stream *stream, uint32_t interest)
{
    nethernet_tcp_stream_os *os = stream->os;

    if (os->interest != interest) {
        os->interest = interest;
        nethernet_event_loop_unix_modify(stream->loop, os->fd, interest, &os->watch);
    }
}

static void tcp_stream_unix_send_queued(nethernet_tcp_stream *stream, bool from_event)
{
    nethernet_tcp_stream_os *os = stream->os;

    while (nethernet_byte_queue_size(&stream->send_queue) != 0) {
        size_t length = 0;
        const uint8_t *front = nethernet_byte_queue_front(&stream->send_queue, &length);
        ssize_t sent = send(os->fd, front, length, MSG_NOSIGNAL | MSG_DONTWAIT);

        if (sent < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                break;
            }

            /* Outside an event the failure is left for the next readiness report, so a write call never
               runs the owner's on_closed callback. */
            if (!from_event) {
                tcp_stream_unix_set_interest(stream, NETHERNET_POLL_READABLE | NETHERNET_POLL_WRITABLE);

                return;
            }

            nethernet_tcp_stream_handle_failure(stream, nethernet_event_loop_unix_status_from_errno(errno));

            return;
        }

        nethernet_byte_queue_consume(&stream->send_queue, (size_t)sent);
    }

    if (nethernet_byte_queue_size(&stream->send_queue) == 0) {
        tcp_stream_unix_set_interest(stream, NETHERNET_POLL_READABLE);
        nethernet_tcp_stream_handle_drained(stream);

        return;
    }

    tcp_stream_unix_set_interest(stream, NETHERNET_POLL_READABLE | NETHERNET_POLL_WRITABLE);
}

static void tcp_stream_unix_finish_connect(nethernet_tcp_stream *stream)
{
    nethernet_tcp_stream_os *os = stream->os;
    int error = os->connect_error;
    socklen_t length = (socklen_t)sizeof(error);

    if (error == 0 && getsockopt(os->fd, SOL_SOCKET, SO_ERROR, &error, &length) != 0) {
        error = errno;
    }

    if (error != 0) {
        nethernet_tcp_stream_handle_failure(stream, nethernet_event_loop_unix_status_from_errno(error));

        return;
    }

    int enabled = 1;
    setsockopt(os->fd, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof(enabled));
    os->connected = true;
    tcp_stream_unix_set_interest(stream, NETHERNET_POLL_READABLE);
    nethernet_tcp_stream_handle_connected(stream);
}

static void tcp_stream_unix_read(nethernet_tcp_stream *stream)
{
    nethernet_tcp_stream_os *os = stream->os;

    for (int round = 0; round < TCP_STREAM_UNIX_READ_ROUNDS; round++) {
        ssize_t received = recv(os->fd, os->read_buffer, sizeof(os->read_buffer), MSG_DONTWAIT);

        if (received > 0) {
            nethernet_tcp_stream_handle_data(stream, os->read_buffer, (size_t)received);

            if (stream->state == NETHERNET_TCP_STREAM_CLOSED) {
                return;
            }

            continue;
        }

        if (received == 0) {
            nethernet_tcp_stream_handle_failure(stream, NETHERNET_STATUS_CLOSED);

            return;
        }

        if (errno != EAGAIN && errno != EINTR) {
            nethernet_tcp_stream_handle_failure(stream, nethernet_event_loop_unix_status_from_errno(errno));
        }

        return;
    }
}

static void tcp_stream_unix_on_ready(nethernet_poll_watch *watch, uint32_t events)
{
    nethernet_tcp_stream_os *os = NETHERNET_CONTAINER_OF(watch, nethernet_tcp_stream_os, watch);
    nethernet_tcp_stream *stream = os->owner;

    if (stream->state == NETHERNET_TCP_STREAM_CLOSED) {
        return;
    }

    if (!os->connected) {
        tcp_stream_unix_finish_connect(stream);

        return;
    }

    if ((events & (NETHERNET_POLL_READABLE | NETHERNET_POLL_HANGUP | NETHERNET_POLL_ERROR)) != 0) {
        tcp_stream_unix_read(stream);
    }

    if (stream->state != NETHERNET_TCP_STREAM_CLOSED && (events & NETHERNET_POLL_WRITABLE) != 0) {
        tcp_stream_unix_send_queued(stream, true);
    }
}

static nethernet_status tcp_stream_unix_create_os(nethernet_tcp_stream *stream, int fd, bool connected,
                                                  uint32_t interest)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(stream->loop);
    nethernet_tcp_stream_os *os = nethernet_allocate_zeroed(allocator, sizeof(*os), alignof(nethernet_tcp_stream_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->fd = fd;
    os->owner = stream;
    os->connected = connected;
    os->interest = interest;
    os->watch.on_ready = tcp_stream_unix_on_ready;

    if (nethernet_event_loop_unix_watch(stream->loop, fd, interest, &os->watch) != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, os, sizeof(*os));

        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    stream->os = os;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tcp_stream_os_connect(nethernet_tcp_stream *stream, const nethernet_socket_address *remote)
{
    int domain = stream->remote.family == NETHERNET_ADDRESS_IPV6 ? AF_INET6 : AF_INET;
    int fd = socket(domain, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP);

    if (fd < 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    /* Immediate failures are reported through on_closed like asynchronous ones. */
    int connect_error = 0;

    if (connect(fd, (const struct sockaddr *)(const void *)remote->storage, (socklen_t)remote->length) != 0 &&
        errno != EINPROGRESS) {
        connect_error = errno;
    }

    nethernet_status status = tcp_stream_unix_create_os(stream, fd, false,
                                                        NETHERNET_POLL_READABLE | NETHERNET_POLL_WRITABLE);

    if (status != NETHERNET_STATUS_OK) {
        close(fd);

        return status;
    }

    stream->os->connect_error = connect_error;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tcp_stream_unix_adopt(nethernet_event_loop *loop, int fd,
                                                 const nethernet_socket_address *remote,
                                                 nethernet_tcp_stream **out_stream)
{
    nethernet_address remote_address;

    if (nethernet_socket_address_to_address(remote, &remote_address) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    nethernet_tcp_stream *stream = NULL;
    nethernet_status status = nethernet_tcp_stream_create_record(loop, NETHERNET_TCP_STREAM_OPEN, &remote_address,
                                                                 &stream);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    status = tcp_stream_unix_create_os(stream, fd, true, NETHERNET_POLL_READABLE);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tcp_stream_discard_record(stream);

        return status;
    }

    int enabled = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof(enabled));
    *out_stream = stream;

    return NETHERNET_STATUS_OK;
}

void nethernet_tcp_stream_os_start(nethernet_tcp_stream *stream)
{
    /* The watch exists since the stream was adopted, and its events only arrive in a later round of the loop. */
    (void)stream;
}

void nethernet_tcp_stream_os_flush(nethernet_tcp_stream *stream)
{
    if (stream->os->connected) {
        tcp_stream_unix_send_queued(stream, false);
    }
}

void nethernet_tcp_stream_os_close(nethernet_tcp_stream *stream, bool graceful)
{
    nethernet_tcp_stream_os *os = stream->os;

    if (graceful) {
        shutdown(os->fd, SHUT_WR);
    }

    nethernet_event_loop_unix_unwatch(stream->loop, os->fd);
    close(os->fd);
    os->fd = -1;
    nethernet_tcp_stream_retire(stream);
}

void nethernet_tcp_stream_os_free(nethernet_tcp_stream *stream)
{
    nethernet_release(nethernet_event_loop_allocator(stream->loop), stream->os, sizeof(*stream->os));
    stream->os = NULL;
}
