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
 * @file udp_socket_unix.c
 * @brief Linux variant of the UDP socket: recvmmsg batches on an epoll readiness watch.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#define _GNU_SOURCE

#include <errno.h>
#include <netinet/in.h>
#include <stdalign.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_unix.h"
#include "platform/net/udp_socket/udp_socket_os.h"

#define UDP_SOCKET_UNIX_BATCH       32
#define UDP_SOCKET_UNIX_LARGE_BATCH 2
#define UDP_SOCKET_UNIX_ROUNDS      8

struct nethernet_udp_socket_os {
    int fd;
    nethernet_poll_watch watch;
    nethernet_udp_socket *owner;
    struct mmsghdr headers[UDP_SOCKET_UNIX_BATCH];
    struct iovec vectors[UDP_SOCKET_UNIX_BATCH];
    nethernet_socket_address sources[UDP_SOCKET_UNIX_BATCH];
    unsigned int batch;
    size_t capacity;
    uint8_t *buffers;
};

static void udp_socket_unix_prepare_batch(nethernet_udp_socket_os *os)
{
    for (unsigned int index = 0; index < os->batch; index++) {
        os->vectors[index].iov_base = os->buffers + (index * os->capacity);
        os->vectors[index].iov_len = os->capacity;
        memset(&os->headers[index], 0, sizeof(os->headers[index]));
        os->headers[index].msg_hdr.msg_name = os->sources[index].storage;
        os->headers[index].msg_hdr.msg_namelen = (socklen_t)sizeof(os->sources[index].storage);
        os->headers[index].msg_hdr.msg_iov = &os->vectors[index];
        os->headers[index].msg_hdr.msg_iovlen = 1;
    }
}

static void udp_socket_unix_on_ready(nethernet_poll_watch *watch, uint32_t events)
{
    (void)events;
    nethernet_udp_socket_os *os = NETHERNET_CONTAINER_OF(watch, nethernet_udp_socket_os, watch);
    nethernet_udp_socket *udp = os->owner;

    for (int round = 0; round < UDP_SOCKET_UNIX_ROUNDS && !udp->closed; round++) {
        udp_socket_unix_prepare_batch(os);
        int count = recvmmsg(os->fd, os->headers, os->batch, MSG_DONTWAIT, NULL);

        if (count <= 0) {
            break;
        }

        for (int index = 0; index < count && !udp->closed; index++) {
            struct msghdr *header = &os->headers[index].msg_hdr;

            if (((unsigned)header->msg_flags & (unsigned)MSG_TRUNC) != 0u) {
                continue;
            }

            os->sources[index].length = (uint32_t)header->msg_namelen;
            nethernet_udp_socket_deliver(udp, &os->sources[index], (const uint8_t *)os->vectors[index].iov_base,
                                         os->headers[index].msg_len);
        }

        if ((unsigned int)count < os->batch) {
            break;
        }
    }
}

static nethernet_status udp_socket_unix_configure(int fd, nethernet_address_family family,
                                                  const nethernet_udp_socket_options *options)
{
    int enabled = 1;

    if (family == NETHERNET_ADDRESS_IPV6) {
        int ipv6_only = options->dual_stack ? 0 : 1;

        if (setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &ipv6_only, sizeof(ipv6_only)) != 0) {
            return NETHERNET_STATUS_SYSTEM_FAILURE;
        }
    }

    if (options->broadcast && setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    int receive_bytes = (int)options->receive_buffer_bytes;
    int send_bytes = (int)options->send_buffer_bytes;

    if (receive_bytes > 0) {
        setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &receive_bytes, sizeof(receive_bytes));
    }

    if (send_bytes > 0) {
        setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_bytes, sizeof(send_bytes));
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_udp_socket_os_open(nethernet_udp_socket *udp, const nethernet_socket_address *bind_address,
                                              const nethernet_udp_socket_options *options)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(udp->loop);
    nethernet_udp_socket_os *os = nethernet_allocate_zeroed(allocator, sizeof(*os), alignof(nethernet_udp_socket_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->capacity = options->datagram_capacity;
    os->batch = os->capacity > NETHERNET_UDP_RECEIVE_CAPACITY ? UDP_SOCKET_UNIX_LARGE_BATCH : UDP_SOCKET_UNIX_BATCH;
    os->buffers = nethernet_allocate(allocator, os->batch * os->capacity, 1);

    if (os->buffers == NULL) {
        nethernet_release(allocator, os, sizeof(*os));

        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    int domain = udp->family == NETHERNET_ADDRESS_IPV6 ? AF_INET6 : AF_INET;
    os->fd = socket(domain, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_UDP);
    os->owner = udp;
    os->watch.on_ready = udp_socket_unix_on_ready;
    nethernet_status status = NETHERNET_STATUS_SYSTEM_FAILURE;

    if (os->fd >= 0) {
        status = udp_socket_unix_configure(os->fd, udp->family, options);
    }

    if (status == NETHERNET_STATUS_OK && bind(os->fd, (const struct sockaddr *)(const void *)bind_address->storage,
                                              (socklen_t)bind_address->length) != 0) {
        status = nethernet_event_loop_unix_status_from_errno(errno);
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_event_loop_unix_watch(udp->loop, os->fd, NETHERNET_POLL_READABLE, &os->watch);
    }

    if (status != NETHERNET_STATUS_OK) {
        if (os->fd >= 0) {
            close(os->fd);
        }

        nethernet_release(allocator, os->buffers, os->batch * os->capacity);
        nethernet_release(allocator, os, sizeof(*os));

        return status;
    }

    udp->os = os;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_udp_socket_os_send(nethernet_udp_socket *udp, const nethernet_socket_address *destination,
                                              const void *data, size_t size)
{
    ssize_t sent = sendto(udp->os->fd, data, size, MSG_DONTWAIT | MSG_NOSIGNAL,
                          (const struct sockaddr *)(const void *)destination->storage, (socklen_t)destination->length);

    if (sent < 0) {
        return nethernet_event_loop_unix_status_from_errno(errno);
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_udp_socket_os_local_address(const nethernet_udp_socket *udp,
                                                       nethernet_socket_address *out_address)
{
    socklen_t length = (socklen_t)sizeof(out_address->storage);

    if (getsockname(udp->os->fd, (struct sockaddr *)(void *)out_address->storage, &length) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    out_address->length = (uint32_t)length;

    return NETHERNET_STATUS_OK;
}

void nethernet_udp_socket_os_close(nethernet_udp_socket *udp)
{
    nethernet_event_loop_unix_unwatch(udp->loop, udp->os->fd);
    close(udp->os->fd);
    udp->os->fd = -1;
    nethernet_udp_socket_retire(udp);
}

void nethernet_udp_socket_os_free(nethernet_udp_socket *udp)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(udp->loop);
    nethernet_release(allocator, udp->os->buffers, udp->os->batch * udp->os->capacity);
    nethernet_release(allocator, udp->os, sizeof(*udp->os));
    udp->os = NULL;
}
