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
 * @file tcp_listener_win.c
 * @brief Windows variant of the TCP listener: overlapped AcceptEx on a completion port.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#include <stdalign.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_win.h"
#include "platform/net/tcp_listener/tcp_listener_os.h"
#include "platform/net/tcp_stream/tcp_stream_win.h"
#include "platform/net/winsock_constants_win.h"

#define TCP_LISTENER_WIN_ACCEPTS      8
#define TCP_LISTENER_WIN_ADDRESS_SIZE ((DWORD)(sizeof(SOCKADDR_STORAGE) + 16))

typedef struct tcp_listener_win_accept {
    nethernet_completion completion;
    nethernet_tcp_listener_os *os;
    SOCKET accepted;
    uint8_t addresses[2 * (sizeof(SOCKADDR_STORAGE) + 16)];
} tcp_listener_win_accept;

struct nethernet_tcp_listener_os {
    SOCKET handle;
    nethernet_tcp_listener *owner;
    int domain;
    uint32_t pending;
    LPFN_ACCEPTEX accept_ex;
    LPFN_GETACCEPTEXSOCKADDRS get_addresses;
    tcp_listener_win_accept accepts[TCP_LISTENER_WIN_ACCEPTS];
};

static void tcp_listener_win_post(tcp_listener_win_accept *accept)
{
    nethernet_tcp_listener_os *os = accept->os;
    accept->accepted =
        WSASocketW(os->domain, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);

    if (accept->accepted == INVALID_SOCKET) {
        return;
    }

    DWORD received = 0;
    nethernet_completion_reset(&accept->completion);

    if (!os->accept_ex(os->handle, accept->accepted, accept->addresses, 0, TCP_LISTENER_WIN_ADDRESS_SIZE,
                       TCP_LISTENER_WIN_ADDRESS_SIZE, &received, &accept->completion.overlapped) &&
        WSAGetLastError() != ERROR_IO_PENDING) {
        closesocket(accept->accepted);
        accept->accepted = INVALID_SOCKET;

        return;
    }

    os->pending++;
    nethernet_event_loop_win_issued(os->owner->loop);
}

static void tcp_listener_win_hand_over(tcp_listener_win_accept *accept)
{
    const nethernet_tcp_listener_os *os = accept->os;
    const SOCKET accepted = accept->accepted;
    accept->accepted = INVALID_SOCKET;

    if (setsockopt(accepted, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT, (const char *)&os->handle, sizeof(os->handle)) !=
        0) {
        closesocket(accepted);

        return;
    }

    SOCKADDR *local = NULL;
    SOCKADDR *remote = NULL;
    INT local_length = 0;
    INT remote_length = 0;
    os->get_addresses(accept->addresses, 0, TCP_LISTENER_WIN_ADDRESS_SIZE, TCP_LISTENER_WIN_ADDRESS_SIZE, &local,
                      &local_length, &remote, &remote_length);

    nethernet_socket_address remote_address = {0};

    if (remote == NULL || remote_length <= 0 || (size_t)remote_length > sizeof(remote_address.storage)) {
        closesocket(accepted);

        return;
    }

    memcpy(remote_address.storage, remote, (size_t)remote_length);
    remote_address.length = (uint32_t)remote_length;
    nethernet_tcp_stream *stream = NULL;

    if (nethernet_tcp_stream_win_adopt(os->owner->loop, accepted, &remote_address, &stream) != NETHERNET_STATUS_OK) {
        closesocket(accepted);

        return;
    }

    nethernet_tcp_listener_deliver(os->owner, stream);
}

static void tcp_listener_win_on_accept(nethernet_completion *completion, const DWORD bytes,
                                       const nethernet_status status)
{
    (void)bytes;
    tcp_listener_win_accept *accept = (tcp_listener_win_accept *)completion;
    nethernet_tcp_listener_os *os = accept->os;
    nethernet_tcp_listener *listener = os->owner;
    os->pending--;

    if (listener->closed || status != NETHERNET_STATUS_OK) {
        if (accept->accepted != INVALID_SOCKET) {
            closesocket(accept->accepted);
            accept->accepted = INVALID_SOCKET;
        }
    } else {
        tcp_listener_win_hand_over(accept);
    }

    if (listener->closed) {
        if (os->pending == 0) {
            nethernet_tcp_listener_retire(listener);
        }

        return;
    }

    tcp_listener_win_post(accept);
}

static bool tcp_listener_win_load_extensions(nethernet_tcp_listener_os *os)
{
    GUID accept_identifier = WSAID_ACCEPTEX;
    GUID addresses_identifier = WSAID_GETACCEPTEXSOCKADDRS;
    DWORD returned = 0;

    return WSAIoctl(os->handle, NETHERNET_WINSOCK_SIO_GET_EXTENSION_FUNCTION_POINTER, &accept_identifier,
                    sizeof(accept_identifier), &os->accept_ex, sizeof(os->accept_ex), &returned, NULL, NULL) == 0 &&
           WSAIoctl(os->handle, NETHERNET_WINSOCK_SIO_GET_EXTENSION_FUNCTION_POINTER, &addresses_identifier,
                    sizeof(addresses_identifier), &os->get_addresses, sizeof(os->get_addresses), &returned, NULL,
                    NULL) == 0;
}

nethernet_status nethernet_tcp_listener_os_open(nethernet_tcp_listener *listener,
                                                const nethernet_socket_address *bind_address, const uint32_t backlog)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(listener->loop);
    nethernet_tcp_listener_os *os = nethernet_allocate_zeroed(allocator, sizeof(*os),
                                                              alignof(nethernet_tcp_listener_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->domain = listener->family == NETHERNET_ADDRESS_IPV6 ? AF_INET6 : AF_INET;
    os->handle =
        WSASocketW(os->domain, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
    os->owner = listener;
    nethernet_status status = os->handle != INVALID_SOCKET ? NETHERNET_STATUS_OK : NETHERNET_STATUS_SYSTEM_FAILURE;

    if (status == NETHERNET_STATUS_OK) {
        const BOOL exclusive = TRUE;
        const DWORD ipv6_only = 0;
        setsockopt(os->handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&exclusive, sizeof(exclusive));

        if (os->domain == AF_INET6) {
            setsockopt(os->handle, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&ipv6_only, sizeof(ipv6_only));
        }

        const void *const native = bind_address->storage;

        if (bind(os->handle, native, (int)bind_address->length) != 0) {
            status = nethernet_event_loop_win_status_from_error(WSAGetLastError());
        }
    }

    if (status == NETHERNET_STATUS_OK && listen(os->handle, backlog > SOMAXCONN ? SOMAXCONN : (int)backlog) != 0) {
        status = nethernet_event_loop_win_status_from_error(WSAGetLastError());
    }

    if (status == NETHERNET_STATUS_OK && !tcp_listener_win_load_extensions(os)) {
        status = NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_event_loop_win_attach(listener->loop, os->handle);
    }

    if (status != NETHERNET_STATUS_OK) {
        if (os->handle != INVALID_SOCKET) {
            closesocket(os->handle);
        }

        nethernet_release(allocator, os, sizeof(*os));

        return status;
    }

    listener->os = os;

    for (int index = 0; index < TCP_LISTENER_WIN_ACCEPTS; index++) {
        os->accepts[index].os = os;
        os->accepts[index].accepted = INVALID_SOCKET;
        os->accepts[index].completion.on_complete = tcp_listener_win_on_accept;
        tcp_listener_win_post(&os->accepts[index]);
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tcp_listener_os_local_address(const nethernet_tcp_listener *listener,
                                                         nethernet_socket_address *out_address)
{
    int length = sizeof(out_address->storage);
    void *const native = out_address->storage;

    if (getsockname(listener->os->handle, native, &length) != 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    out_address->length = (uint32_t)length;

    return NETHERNET_STATUS_OK;
}

void nethernet_tcp_listener_os_close(nethernet_tcp_listener *listener)
{
    /* Closing cancels the pending accepts; the record is retired when the last one completes. */
    closesocket(listener->os->handle);
    listener->os->handle = INVALID_SOCKET;

    if (listener->os->pending == 0) {
        nethernet_tcp_listener_retire(listener);
    }
}

void nethernet_tcp_listener_os_free(nethernet_tcp_listener *listener)
{
    nethernet_release(nethernet_event_loop_allocator(listener->loop), listener->os, sizeof(*listener->os));
    listener->os = NULL;
}
