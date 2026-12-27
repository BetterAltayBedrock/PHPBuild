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
 * @file tcp_stream.c
 * @brief TCP connection: state machine, send queue and callback delivery shared by both platforms.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/base/container_of.h"
#include "platform/net/tcp_stream/tcp_stream.h"

#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>

#include "core/memory/allocation.h"
#include "platform/net/tcp_stream/tcp_stream_os.h"

nethernet_status nethernet_tcp_stream_create_record(nethernet_event_loop *loop, const nethernet_tcp_stream_state state,
                                                    const nethernet_address *remote, nethernet_tcp_stream **out_stream)
{
    const nethernet_allocator *allocator = nethernet_event_loop_allocator(loop);
    nethernet_tcp_stream *stream = nethernet_allocate_zeroed(allocator, sizeof(*stream), alignof(nethernet_tcp_stream));

    if (stream == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    stream->loop = loop;
    stream->state = state;
    stream->remote = *remote;
    nethernet_byte_queue_init(&stream->send_queue, allocator, NETHERNET_TCP_STREAM_QUEUE_LIMIT);
    *out_stream = stream;

    return NETHERNET_STATUS_OK;
}

void nethernet_tcp_stream_discard_record(nethernet_tcp_stream *stream)
{
    nethernet_byte_queue_dispose(&stream->send_queue);
    nethernet_release(nethernet_event_loop_allocator(stream->loop), stream, sizeof(*stream));
}

nethernet_status nethernet_tcp_stream_connect(nethernet_event_loop *loop, const nethernet_address *remote,
                                              const nethernet_tcp_stream_events *events, void *context,
                                              nethernet_tcp_stream **out_stream)
{
    if (out_stream == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_stream = NULL;

    if (loop == NULL || remote == NULL || events == NULL || remote->port == 0 ||
        (remote->family != NETHERNET_ADDRESS_IPV4 && remote->family != NETHERNET_ADDRESS_IPV6)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_socket_address native;
    nethernet_status status = nethernet_socket_address_from_address(remote, remote->family, &native);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_tcp_stream *stream = NULL;
    status = nethernet_tcp_stream_create_record(loop, NETHERNET_TCP_STREAM_CONNECTING, remote, &stream);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_tcp_stream_attach(stream, events, context);
    status = nethernet_tcp_stream_os_connect(stream, &native);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_tcp_stream_discard_record(stream);

        return status;
    }

    *out_stream = stream;

    return NETHERNET_STATUS_OK;
}

void nethernet_tcp_stream_attach(nethernet_tcp_stream *stream, const nethernet_tcp_stream_events *events, void *context)
{
    stream->events = *events;
    stream->context = context;
    stream->attached = true;
}

nethernet_status nethernet_tcp_stream_write(nethernet_tcp_stream *stream, const void *data, const size_t size)
{
    if (stream == NULL || (data == NULL && size != 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (stream->state != NETHERNET_TCP_STREAM_OPEN && stream->state != NETHERNET_TCP_STREAM_CONNECTING) {
        return NETHERNET_STATUS_CLOSED;
    }

    if (size == 0) {
        return NETHERNET_STATUS_OK;
    }

    const nethernet_status status = nethernet_byte_queue_push(&stream->send_queue, data, size);

    if (status == NETHERNET_STATUS_OK && stream->state == NETHERNET_TCP_STREAM_OPEN) {
        nethernet_tcp_stream_os_flush(stream);
    }

    return status;
}

void nethernet_tcp_stream_set_queue_limit(nethernet_tcp_stream *stream, const size_t limit)
{
    nethernet_byte_queue_set_limit(&stream->send_queue, limit);
}

nethernet_address nethernet_tcp_stream_remote_address(const nethernet_tcp_stream *stream)
{
    return stream->remote;
}

static void tcp_stream_finish(nethernet_tcp_stream *stream, const bool graceful)
{
    stream->state = NETHERNET_TCP_STREAM_CLOSED;
    nethernet_byte_queue_dispose(&stream->send_queue);
    nethernet_tcp_stream_os_close(stream, graceful);
}

void nethernet_tcp_stream_close(nethernet_tcp_stream *stream)
{
    if (stream == NULL || stream->state == NETHERNET_TCP_STREAM_CLOSED) {
        return;
    }

    tcp_stream_finish(stream, false);
}

void nethernet_tcp_stream_close_after_flush(nethernet_tcp_stream *stream)
{
    if (stream == NULL || stream->state == NETHERNET_TCP_STREAM_CLOSED) {
        return;
    }

    const bool connected = stream->state == NETHERNET_TCP_STREAM_OPEN || stream->state == NETHERNET_TCP_STREAM_FLUSHING;

    if (connected && nethernet_byte_queue_size(&stream->send_queue) == 0) {
        tcp_stream_finish(stream, true);

        return;
    }

    stream->state = NETHERNET_TCP_STREAM_FLUSHING;

    if (connected) {
        nethernet_tcp_stream_os_flush(stream);
    }
}

void nethernet_tcp_stream_handle_connected(nethernet_tcp_stream *stream)
{
    if (stream->state == NETHERNET_TCP_STREAM_FLUSHING) {
        nethernet_tcp_stream_os_flush(stream);

        return;
    }

    if (stream->state != NETHERNET_TCP_STREAM_CONNECTING) {
        return;
    }

    stream->state = NETHERNET_TCP_STREAM_OPEN;

    if (stream->events.on_connected != NULL) {
        stream->events.on_connected(stream->context);
    }

    if (stream->state == NETHERNET_TCP_STREAM_OPEN && nethernet_byte_queue_size(&stream->send_queue) != 0) {
        nethernet_tcp_stream_os_flush(stream);
    }
}

void nethernet_tcp_stream_handle_data(nethernet_tcp_stream *stream, const uint8_t *data, const size_t size)
{
    if (stream->state == NETHERNET_TCP_STREAM_OPEN && stream->events.on_data != NULL) {
        stream->events.on_data(stream->context, data, size);
    }
}

void nethernet_tcp_stream_handle_failure(nethernet_tcp_stream *stream, const nethernet_status reason)
{
    if (stream->state == NETHERNET_TCP_STREAM_CLOSED) {
        return;
    }

    const bool notify = stream->state == NETHERNET_TCP_STREAM_OPEN || stream->state == NETHERNET_TCP_STREAM_CONNECTING;
    tcp_stream_finish(stream, false);

    if (notify && stream->events.on_closed != NULL) {
        stream->events.on_closed(stream->context, reason);
    }
}

void nethernet_tcp_stream_handle_drained(nethernet_tcp_stream *stream)
{
    if (stream->state == NETHERNET_TCP_STREAM_FLUSHING) {
        tcp_stream_finish(stream, true);
    }
}

static void tcp_stream_release(nethernet_event_loop_retirement *retirement)
{
    nethernet_tcp_stream *stream = NETHERNET_CONTAINER_OF(retirement, nethernet_tcp_stream, retirement);
    nethernet_tcp_stream_os_free(stream);
    nethernet_tcp_stream_discard_record(stream);
}

void nethernet_tcp_stream_retire(nethernet_tcp_stream *stream)
{
    stream->retirement.release = tcp_stream_release;
    nethernet_event_loop_retire(stream->loop, &stream->retirement);
}
