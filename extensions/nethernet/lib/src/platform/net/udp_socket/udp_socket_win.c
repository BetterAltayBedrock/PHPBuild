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
 * @file udp_socket_win.c
 * @brief Windows variant of the UDP socket: overlapped receives completed on the loop's completion port.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdalign.h>
#include <stddef.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_win.h"
#include "platform/net/udp_socket/udp_socket_os.h"
#include "platform/net/winsock_constants_win.h"

#define UDP_SOCKET_WIN_RECEIVES       32
#define UDP_SOCKET_WIN_LARGE_RECEIVES 2
#define UDP_SOCKET_WIN_POST_ATTEMPTS  4

typedef struct udp_socket_win_receive {
    nethernet_completion completion;
    nethernet_udp_socket_os *os;
    WSABUF buffer;
    DWORD flags;
    INT source_length;
    SOCKADDR_STORAGE source;
    uint8_t *data;
} udp_socket_win_receive;

struct nethernet_udp_socket_os {
    SOCKET handle;
    nethernet_udp_socket *owner;
    uint32_t pending;
    uint32_t count;
    size_t capacity;
    uint8_t *buffers;
    udp_socket_win_receive receives[UDP_SOCKET_WIN_RECEIVES];
};

/* Errors that report one datagram or an earlier send; the socket itself still receives. */
static bool udp_socket_win_error_is_transient(const int error)
{
    return error == WSAECONNRESET || error == WSAENETRESET || error == WSAEMSGSIZE || error == WSAENETUNREACH;
}

static bool udp_socket_win_try_post(udp_socket_win_receive *receive)
{
    nethernet_udp_socket_os *os = receive->os;
    nethernet_completion_reset(&receive->completion);
    receive->buffer.buf = (CHAR *)receive->data;
    receive->buffer.len = (ULONG)os->capacity;
    receive->flags = 0;
    receive->source_length = (INT)sizeof(receive->source);

    const int result = WSARecvFrom(os->handle, &receive->buffer, 1, NULL, &receive->flags, (SOCKADDR *)&receive->source,
                                   &receive->source_length, &receive->completion.overlapped, NULL);

    return result == 0 || WSAGetLastError() == WSA_IO_PENDING;
}

static void udp_socket_win_post(udp_socket_win_receive *receive)
{
    for (int attempt = 0; attempt < UDP_SOCKET_WIN_POST_ATTEMPTS; attempt++) {
        if (udp_socket_win_try_post(receive)) {
            receive->os->pending++;
            nethernet_event_loop_win_issued(receive->os->owner->loop);

            return;
        }

        if (!udp_socket_win_error_is_transient(WSAGetLastError())) {
            return;
        }
    }
}

static void udp_socket_win_on_complete(nethernet_completion *completion, const DWORD bytes,
                                       const nethernet_status status)
{
    udp_socket_win_receive *receive = (udp_socket_win_receive *)completion;
    nethernet_udp_socket_os *os = receive->os;
    nethernet_udp_socket *udp = os->owner;
    os->pending--;

    if (!udp->closed && status == NETHERNET_STATUS_OK) {
        nethernet_socket_address source;
        memcpy(source.storage, &receive->source, sizeof(receive->source));
        source.length = (uint32_t)receive->source_length;
        nethernet_udp_socket_deliver(udp, &source, receive->data, bytes);
    }

    if (udp->closed) {
        if (os->pending == 0) {
            nethernet_udp_socket_retire(udp);
        }

        return;
    }

    udp_socket_win_post(receive);
}

static nethernet_status udp_socket_win_configure(const SOCKET handle, const nethernet_address_family family,
                                                 const nethernet_udp_socket_options *options)
{
    u_long non_blocking = 1;
    BOOL report_errors = FALSE;
    DWORD returned = 0;

    if (ioctlsocket(handle, (long)NETHERNET_WINSOCK_FIONBIO, &non_blocking) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    /* Without these, an ICMP port unreachable or time exceeded makes the next receive fail. */
    WSAIoctl(handle, NETHERNET_WINSOCK_SIO_UDP_CONNRESET, &report_errors, sizeof(report_errors), NULL, 0, &returned,
             NULL, NULL);
    WSAIoctl(handle, NETHERNET_WINSOCK_SIO_UDP_NETRESET, &report_errors, sizeof(report_errors), NULL, 0, &returned,
             NULL, NULL);

    if (family == NETHERNET_ADDRESS_IPV6) {
        const DWORD ipv6_only = options->dual_stack ? 0 : 1;

        if (setsockopt(handle, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&ipv6_only, sizeof(ipv6_only)) != 0) {
            return NETHERNET_STATUS_SYSTEM_FAILURE;
        }
    }

    const BOOL broadcast = options->broadcast ? TRUE : FALSE;
    const BOOL exclusive = TRUE;
    const int receive_bytes = (int)options->receive_buffer_bytes;
    const int send_bytes = (int)options->send_buffer_bytes;

    if (broadcast && setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (const char *)&broadcast, sizeof(broadcast)) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    setsockopt(handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&exclusive, sizeof(exclusive));

    if (receive_bytes > 0) {
        setsockopt(handle, SOL_SOCKET, SO_RCVBUF, (const char *)&receive_bytes, sizeof(receive_bytes));
    }

    if (send_bytes > 0) {
        setsockopt(handle, SOL_SOCKET, SO_SNDBUF, (const char *)&send_bytes, sizeof(send_bytes));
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
    os->count = os->capacity > NETHERNET_UDP_RECEIVE_CAPACITY ? UDP_SOCKET_WIN_LARGE_RECEIVES : UDP_SOCKET_WIN_RECEIVES;
    os->buffers = nethernet_allocate(allocator, os->count * os->capacity, 1);

    if (os->buffers == NULL) {
        nethernet_release(allocator, os, sizeof(*os));

        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    const int domain = udp->family == NETHERNET_ADDRESS_IPV6 ? AF_INET6 : AF_INET;
    os->handle = WSASocketW(domain, SOCK_DGRAM, IPPROTO_UDP, NULL, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
    os->owner = udp;
    nethernet_status status = NETHERNET_STATUS_SYSTEM_FAILURE;

    if (os->handle != INVALID_SOCKET) {
        status = udp_socket_win_configure(os->handle, udp->family, options);
    }

    const void *const native = bind_address->storage;

    if (status == NETHERNET_STATUS_OK && bind(os->handle, native, (int)bind_address->length) != 0) {
        status = nethernet_event_loop_win_status_from_error(WSAGetLastError());
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_event_loop_win_attach(udp->loop, os->handle);
    }

    if (status != NETHERNET_STATUS_OK) {
        if (os->handle != INVALID_SOCKET) {
            closesocket(os->handle);
        }

        nethernet_release(allocator, os->buffers, os->count * os->capacity);
        nethernet_release(allocator, os, sizeof(*os));

        return status;
    }

    udp->os = os;

    for (uint32_t index = 0; index < os->count; index++) {
        os->receives[index].os = os;
        os->receives[index].data = os->buffers + (index * os->capacity);
        os->receives[index].completion.on_complete = udp_socket_win_on_complete;
        udp_socket_win_post(&os->receives[index]);
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_udp_socket_os_send(nethernet_udp_socket *udp, const nethernet_socket_address *destination,
                                              const void *data, const size_t size)
{
    if (size > INT32_MAX) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    const void *const native = destination->storage;
    const int sent = sendto(udp->os->handle, data, (int)size, 0, native, (int)destination->length);

    if (sent == SOCKET_ERROR) {
        return nethernet_event_loop_win_status_from_error(WSAGetLastError());
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_udp_socket_os_local_address(const nethernet_udp_socket *udp,
                                                       nethernet_socket_address *out_address)
{
    int length = sizeof(out_address->storage);
    void *const native = out_address->storage;

    if (getsockname(udp->os->handle, native, &length) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    out_address->length = (uint32_t)length;

    return NETHERNET_STATUS_OK;
}

void nethernet_udp_socket_os_close(nethernet_udp_socket *udp)
{
    /* Closing cancels the pending receives; the record is retired when the last one completes. */
    closesocket(udp->os->handle);
    udp->os->handle = INVALID_SOCKET;

    if (udp->os->pending == 0) {
        nethernet_udp_socket_retire(udp);
    }
}

void nethernet_udp_socket_os_free(nethernet_udp_socket *udp)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(udp->loop);
    nethernet_release(allocator, udp->os->buffers, udp->os->count * udp->os->capacity);
    nethernet_release(allocator, udp->os, sizeof(*udp->os));
    udp->os = NULL;
}
