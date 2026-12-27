/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file byte_stream.c
 * @brief Connected byte stream seen through a small interface.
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
