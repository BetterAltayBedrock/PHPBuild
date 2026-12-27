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
 * @file tcp_stream_win.c
 * @brief Windows variant of the TCP stream: overlapped receive, send and connect on a completion port.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#include <limits.h>
#include <stdalign.h>

#include "core/base/container_of.h"
#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_win.h"
#include "platform/net/tcp_stream/tcp_stream_os.h"
#include "platform/net/tcp_stream/tcp_stream_win.h"
#include "platform/net/winsock_constants_win.h"

#define TCP_STREAM_WIN_READ_SIZE 16384

struct nethernet_tcp_stream_os {
    SOCKET handle;
    nethernet_tcp_stream *owner;
    uint32_t pending;
    bool connected;
    bool sending;
    nethernet_completion receive_completion;
    nethernet_completion send_completion;
    nethernet_completion connect_completion;
    WSABUF receive_buffer;
    WSABUF send_buffer;
    DWORD receive_flags;
    uint8_t read_buffer[TCP_STREAM_WIN_READ_SIZE];
};

/* Returns true when the stream was closed and the completion must stop. */
static bool tcp_stream_win_settle(nethernet_tcp_stream_os *os)
{
    os->pending--;

    if (os->owner->state != NETHERNET_TCP_STREAM_CLOSED) {
        return false;
    }

    if (os->pending == 0) {
        nethernet_tcp_stream_retire(os->owner);
    }

    return true;
}

static void tcp_stream_win_post_receive(nethernet_tcp_stream_os *os)
{
    nethernet_completion_reset(&os->receive_completion);
    os->receive_buffer.buf = (CHAR *)os->read_buffer;
    os->receive_buffer.len = (ULONG)sizeof(os->read_buffer);
    os->receive_flags = 0;

    if (WSARecv(os->handle, &os->receive_buffer, 1, NULL, &os->receive_flags, &os->receive_completion.overlapped,
                NULL) == 0 ||
        WSAGetLastError() == WSA_IO_PENDING) {
        os->pending++;
        nethernet_event_loop_win_issued(os->owner->loop);

        return;
    }

    nethernet_tcp_stream_handle_failure(os->owner, nethernet_event_loop_win_status_from_error(WSAGetLastError()));
}

static void tcp_stream_win_post_send(nethernet_tcp_stream_os *os)
{
    nethernet_tcp_stream *stream = os->owner;

    if (os->sending || !os->connected || stream->state == NETHERNET_TCP_STREAM_CLOSED) {
        return;
    }

    size_t length = 0;
    const uint8_t *front = nethernet_byte_queue_front(&stream->send_queue, &length);

    if (front == NULL) {
        nethernet_tcp_stream_handle_drained(stream);

        return;
    }

    nethernet_completion_reset(&os->send_completion);
    os->send_buffer.buf = (CHAR *)front;
    os->send_buffer.len = (ULONG)(length > ULONG_MAX ? ULONG_MAX : length);

    if (WSASend(os->handle, &os->send_buffer, 1, NULL, 0, &os->send_completion.overlapped, NULL) == 0 ||
        WSAGetLastError() == WSA_IO_PENDING) {
        os->pending++;
        nethernet_event_loop_win_issued(stream->loop);
        os->sending = true;

        return;
    }

    nethernet_tcp_stream_handle_failure(stream, nethernet_event_loop_win_status_from_error(WSAGetLastError()));
}

static void tcp_stream_win_on_receive(nethernet_completion *completion, const DWORD bytes,
                                      const nethernet_status status)
{
    nethernet_tcp_stream_os *os = NETHERNET_CONTAINER_OF(completion, nethernet_tcp_stream_os, receive_completion);
    nethernet_tcp_stream *stream = os->owner;

    if (tcp_stream_win_settle(os)) {
        return;
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tcp_stream_handle_failure(stream,
                                            status == NETHERNET_STATUS_CLOSED ? NETHERNET_STATUS_CONNECTION_RESET
                                                                              : status);

        return;
    }

    if (bytes == 0) {
        nethernet_tcp_stream_handle_failure(stream, NETHERNET_STATUS_CLOSED);

        return;
    }

    nethernet_tcp_stream_handle_data(stream, os->read_buffer, bytes);

    if (stream->state != NETHERNET_TCP_STREAM_CLOSED) {
        tcp_stream_win_post_receive(os);
    }
}

static void tcp_stream_win_on_send(nethernet_completion *completion, const DWORD bytes, const nethernet_status status)
{
    nethernet_tcp_stream_os *os = NETHERNET_CONTAINER_OF(completion, nethernet_tcp_stream_os, send_completion);
    nethernet_tcp_stream *stream = os->owner;
    os->sending = false;

    if (tcp_stream_win_settle(os)) {
        return;
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tcp_stream_handle_failure(stream, status);

        return;
    }

    nethernet_byte_queue_consume(&stream->send_queue, bytes);
    tcp_stream_win_post_send(os);
}

static void tcp_stream_win_on_connect(nethernet_completion *completion, const DWORD bytes,
                                      const nethernet_status status)
{
    (void)bytes;
    nethernet_tcp_stream_os *os = NETHERNET_CONTAINER_OF(completion, nethernet_tcp_stream_os, connect_completion);
    nethernet_tcp_stream *stream = os->owner;

    if (tcp_stream_win_settle(os)) {
        return;
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tcp_stream_handle_failure(stream, status);

        return;
    }

    const BOOL enabled = TRUE;
    setsockopt(os->handle, SOL_SOCKET, SO_UPDATE_CONNECT_CONTEXT, NULL, 0);
    setsockopt(os->handle, IPPROTO_TCP, TCP_NODELAY, (const char *)&enabled, sizeof(enabled));
    os->connected = true;
    tcp_stream_win_post_receive(os);

    if (stream->state != NETHERNET_TCP_STREAM_CLOSED) {
        nethernet_tcp_stream_handle_connected(stream);
    }
}

static nethernet_status tcp_stream_win_create_os(nethernet_tcp_stream *stream, const SOCKET handle)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(stream->loop);
    nethernet_tcp_stream_os *os = nethernet_allocate_zeroed(allocator, sizeof(*os), alignof(nethernet_tcp_stream_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->handle = handle;
    os->owner = stream;
    os->receive_completion.on_complete = tcp_stream_win_on_receive;
    os->send_completion.on_complete = tcp_stream_win_on_send;
    os->connect_completion.on_complete = tcp_stream_win_on_connect;

    if (nethernet_event_loop_win_attach(stream->loop, handle) != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, os, sizeof(*os));

        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    stream->os = os;

    return NETHERNET_STATUS_OK;
}

static LPFN_CONNECTEX tcp_stream_win_load_connect_ex(const SOCKET handle)
{
    GUID identifier = WSAID_CONNECTEX;
    LPFN_CONNECTEX function = NULL;
    DWORD returned = 0;

    if (WSAIoctl(handle, NETHERNET_WINSOCK_SIO_GET_EXTENSION_FUNCTION_POINTER, &identifier, sizeof(identifier),
                 &function, sizeof(function), &returned, NULL, NULL) != 0) {
        return NULL;
    }

    return function;
}

nethernet_status nethernet_tcp_stream_os_connect(nethernet_tcp_stream *stream, const nethernet_socket_address *remote)
{
    const int domain = stream->remote.family == NETHERNET_ADDRESS_IPV6 ? AF_INET6 : AF_INET;
    const SOCKET handle =
        WSASocketW(domain, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);

    if (handle == INVALID_SOCKET) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    /* ConnectEx requires a bound socket. */
    nethernet_socket_address local;
    const void *const local_native = local.storage;
    const nethernet_address any = {.family = stream->remote.family};
    const LPFN_CONNECTEX connect_ex = tcp_stream_win_load_connect_ex(handle);

    if (connect_ex == NULL || nethernet_socket_address_from_address(&any, any.family, &local) != NETHERNET_STATUS_OK ||
        bind(handle, local_native, (int)local.length) != 0) {
        closesocket(handle);

        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    nethernet_status status = tcp_stream_win_create_os(stream, handle);

    if (status != NETHERNET_STATUS_OK) {
        closesocket(handle);

        return status;
    }

    nethernet_tcp_stream_os *os = stream->os;
    nethernet_completion_reset(&os->connect_completion);

    if (!connect_ex(handle, (const void *)remote->storage, (int)remote->length, NULL, 0, NULL,
                    &os->connect_completion.overlapped) &&
        WSAGetLastError() != ERROR_IO_PENDING) {
        status = nethernet_event_loop_win_status_from_error(WSAGetLastError());
        closesocket(handle);
        nethernet_release(nethernet_event_loop_allocator(stream->loop), os, sizeof(*os));
        stream->os = NULL;

        return status;
    }

    os->pending++;
    nethernet_event_loop_win_issued(stream->loop);

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tcp_stream_win_adopt(nethernet_event_loop *loop, const SOCKET handle,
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

    status = tcp_stream_win_create_os(stream, handle);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tcp_stream_discard_record(stream);

        return status;
    }

    const BOOL enabled = TRUE;
    setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, (const char *)&enabled, sizeof(enabled));
    stream->os->connected = true;
    *out_stream = stream;

    return NETHERNET_STATUS_OK;
}

void nethernet_tcp_stream_os_start(nethernet_tcp_stream *stream)
{
    tcp_stream_win_post_receive(stream->os);
}

void nethernet_tcp_stream_os_flush(nethernet_tcp_stream *stream)
{
    tcp_stream_win_post_send(stream->os);
}

void nethernet_tcp_stream_os_close(nethernet_tcp_stream *stream, const bool graceful)
{
    nethernet_tcp_stream_os *os = stream->os;

    /* Winsock resets a connection whose pending receive is cancelled by the close unless sending was shut down
       first, so every close ends with a FIN as on the other platforms; graceful only matters for queued data. */
    (void)graceful;

    if (os->connected) {
        shutdown(os->handle, SD_SEND);
    }

    /* Closing cancels the pending operations; the record is retired when the last one completes. */
    closesocket(os->handle);
    os->handle = INVALID_SOCKET;

    if (os->pending == 0) {
        nethernet_tcp_stream_retire(stream);
    }
}

void nethernet_tcp_stream_os_free(nethernet_tcp_stream *stream)
{
    nethernet_release(nethernet_event_loop_allocator(stream->loop), stream->os, sizeof(*stream->os));
    stream->os = NULL;
}
