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
 * @file tcp_listener.c
 * @brief TCP listener: argument checks, accept delivery and lifetime shared by both platforms.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/base/container_of.h"
#include "platform/net/tcp_listener/tcp_listener.h"

#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>

#include "core/memory/allocation.h"
#include "platform/net/tcp_listener/tcp_listener_os.h"
#include "platform/net/tcp_stream/tcp_stream_os.h"

nethernet_status nethernet_tcp_listener_open(nethernet_event_loop *loop, const nethernet_address *bind_address,
                                             const uint32_t backlog, const nethernet_tcp_accept_handler handler,
                                             void *context, nethernet_tcp_listener **out_listener)
{
    if (out_listener == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_listener = NULL;

    if (loop == NULL || bind_address == NULL || handler == NULL || backlog == 0 ||
        (bind_address->family != NETHERNET_ADDRESS_IPV4 && bind_address->family != NETHERNET_ADDRESS_IPV6)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_socket_address native;
    nethernet_status status = nethernet_socket_address_from_address(bind_address, bind_address->family, &native);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    const nethernet_allocator *allocator = nethernet_event_loop_allocator(loop);
    nethernet_tcp_listener *listener = nethernet_allocate_zeroed(allocator, sizeof(*listener),
                                                                 alignof(nethernet_tcp_listener));

    if (listener == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    listener->loop = loop;
    listener->handler = handler;
    listener->context = context;
    listener->family = bind_address->family;
    status = nethernet_tcp_listener_os_open(listener, &native, backlog);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, listener, sizeof(*listener));

        return status;
    }

    *out_listener = listener;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tcp_listener_local_address(const nethernet_tcp_listener *listener,
                                                      nethernet_address *out_address)
{
    nethernet_socket_address native;
    const nethernet_status status = nethernet_tcp_listener_os_local_address(listener, &native);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    return nethernet_socket_address_to_address(&native, out_address);
}

void nethernet_tcp_listener_close(nethernet_tcp_listener *listener)
{
    if (listener == NULL || listener->closed) {
        return;
    }

    listener->closed = true;
    nethernet_tcp_listener_os_close(listener);
}

void nethernet_tcp_listener_deliver(nethernet_tcp_listener *listener, nethernet_tcp_stream *stream)
{
    listener->handler(listener->context, stream);

    if (stream->state == NETHERNET_TCP_STREAM_CLOSED) {
        return;
    }

    if (!stream->attached) {
        nethernet_tcp_stream_close(stream);

        return;
    }

    nethernet_tcp_stream_os_start(stream);
}

static void tcp_listener_release(nethernet_event_loop_retirement *retirement)
{
    nethernet_tcp_listener *listener = NETHERNET_CONTAINER_OF(retirement, nethernet_tcp_listener, retirement);
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(listener->loop);
    nethernet_tcp_listener_os_free(listener);
    nethernet_release(allocator, listener, sizeof(*listener));
}

void nethernet_tcp_listener_retire(nethernet_tcp_listener *listener)
{
    listener->retirement.release = tcp_listener_release;
    nethernet_event_loop_retire(listener->loop, &listener->retirement);
}
