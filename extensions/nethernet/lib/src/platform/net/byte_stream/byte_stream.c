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
 * @file byte_stream.c
 * @brief Connected byte stream seen through a small interface.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/net/byte_stream/byte_stream.h"

static nethernet_status byte_stream_tcp_write(void *object, const void *data, const size_t size)
{
    return nethernet_tcp_stream_write(object, data, size);
}

static void byte_stream_tcp_close(void *object)
{
    nethernet_tcp_stream_close(object);
}

static void byte_stream_tcp_close_after_flush(void *object)
{
    nethernet_tcp_stream_close_after_flush(object);
}

nethernet_byte_stream nethernet_byte_stream_for_tcp(nethernet_tcp_stream *stream)
{
    static const nethernet_byte_stream_operations operations = {
        .write = byte_stream_tcp_write,
        .close = byte_stream_tcp_close,
        .close_after_flush = byte_stream_tcp_close_after_flush,
    };

    return (nethernet_byte_stream){.operations = &operations, .object = stream};
}

nethernet_status nethernet_byte_stream_write(const nethernet_byte_stream stream, const void *data, const size_t size)
{
    return stream.operations->write(stream.object, data, size);
}

void nethernet_byte_stream_close(const nethernet_byte_stream stream)
{
    stream.operations->close(stream.object);
}

void nethernet_byte_stream_close_after_flush(const nethernet_byte_stream stream)
{
    stream.operations->close_after_flush(stream.object);
}
