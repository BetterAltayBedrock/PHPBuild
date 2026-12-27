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
 * @file udp_socket.c
 * @brief Non-blocking UDP socket: argument checks, address conversion and lifetime.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/base/container_of.h"
#include "platform/net/udp_socket/udp_socket.h"

#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>

#include "core/memory/allocation.h"
#include "platform/net/udp_socket/udp_socket_os.h"

void nethernet_udp_socket_options_init(nethernet_udp_socket_options *options)
{
    *options = (nethernet_udp_socket_options){
        .broadcast = false,
        .dual_stack = true,
        .receive_buffer_bytes = 0,
        .send_buffer_bytes = 0,
        .datagram_capacity = (uint32_t)NETHERNET_UDP_RECEIVE_CAPACITY,
    };
}

nethernet_status nethernet_udp_socket_open(nethernet_event_loop *loop, const nethernet_address *bind_address,
                                           const nethernet_udp_socket_options *options,
                                           const nethernet_udp_receive_handler handler, void *context,
                                           nethernet_udp_socket **out_socket)
{
    if (out_socket == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_socket = NULL;

    if (loop == NULL || bind_address == NULL || options == NULL || handler == NULL ||
        (bind_address->family != NETHERNET_ADDRESS_IPV4 && bind_address->family != NETHERNET_ADDRESS_IPV6) ||
        options->datagram_capacity < NETHERNET_UDP_RECEIVE_CAPACITY ||
        options->datagram_capacity > NETHERNET_UDP_RECEIVE_CAPACITY_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_socket_address native;
    nethernet_status status = nethernet_socket_address_from_address(bind_address, bind_address->family, &native);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    const nethernet_allocator *allocator = nethernet_event_loop_allocator(loop);
    nethernet_udp_socket *socket = nethernet_allocate_zeroed(allocator, sizeof(*socket), alignof(nethernet_udp_socket));

    if (socket == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    socket->loop = loop;
    socket->handler = handler;
    socket->context = context;
    socket->family = bind_address->family;
    status = nethernet_udp_socket_os_open(socket, &native, options);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, socket, sizeof(*socket));

        return status;
    }

    *out_socket = socket;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_udp_socket_send(nethernet_udp_socket *socket, const nethernet_address *destination,
                                           const void *data, const size_t size)
{
    if (socket == NULL || destination == NULL || (data == NULL && size != 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (socket->closed) {
        return NETHERNET_STATUS_CLOSED;
    }

    nethernet_socket_address native;
    const nethernet_status status = nethernet_socket_address_from_address(destination, socket->family, &native);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    return nethernet_udp_socket_os_send(socket, &native, data, size);
}

nethernet_status nethernet_udp_socket_local_address(const nethernet_udp_socket *socket, nethernet_address *out_address)
{
    nethernet_socket_address native;
    const nethernet_status status = nethernet_udp_socket_os_local_address(socket, &native);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    return nethernet_socket_address_to_address(&native, out_address);
}

void nethernet_udp_socket_close(nethernet_udp_socket *socket)
{
    if (socket == NULL || socket->closed) {
        return;
    }

    socket->closed = true;
    nethernet_udp_socket_os_close(socket);
}

void nethernet_udp_socket_deliver(nethernet_udp_socket *socket, const nethernet_socket_address *source,
                                  const uint8_t *data, const size_t size)
{
    nethernet_address address;

    if (socket->closed || nethernet_socket_address_to_address(source, &address) != NETHERNET_STATUS_OK) {
        return;
    }

    socket->handler(socket->context, &address, data, size);
}

static void udp_socket_release(nethernet_event_loop_retirement *retirement)
{
    nethernet_udp_socket *socket = NETHERNET_CONTAINER_OF(retirement, nethernet_udp_socket, retirement);
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(socket->loop);
    nethernet_udp_socket_os_free(socket);
    nethernet_release(allocator, socket, sizeof(*socket));
}

void nethernet_udp_socket_retire(nethernet_udp_socket *socket)
{
    socket->retirement.release = udp_socket_release;
    nethernet_event_loop_retire(socket->loop, &socket->retirement);
}
