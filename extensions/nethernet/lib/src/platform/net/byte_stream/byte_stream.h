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
 * @file byte_stream.h
 * @brief Connected byte stream seen through a small interface, so protocols run over TCP or TLS alike.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_BYTE_STREAM_BYTE_STREAM_H
#define NETHERNET_PLATFORM_NET_BYTE_STREAM_BYTE_STREAM_H

#include <stddef.h>

#include "nethernet/status.h"
#include "platform/net/tcp_stream/tcp_stream.h"

/** @brief Operations of a stream implementation. */
typedef struct nethernet_byte_stream_operations {
    /** @brief Queues bytes entirely or not at all. */
    nethernet_status (*write)(void *object, const void *data, size_t size);

    /** @brief Closes at once; no callback follows. */
    void (*close)(void *object);

    /** @brief Sends what is queued, then closes; no callback follows. */
    void (*close_after_flush)(void *object);
} nethernet_byte_stream_operations;

/** @brief Stream handle: an implementation and its object. */
typedef struct nethernet_byte_stream {
    const nethernet_byte_stream_operations *operations; /**< Implementation. */
    void *object;                                       /**< Stream object. */
} nethernet_byte_stream;

/** @brief Returns the handle of a TCP stream. */
nethernet_byte_stream nethernet_byte_stream_for_tcp(nethernet_tcp_stream *stream);

/** @brief Queues bytes; see nethernet_byte_stream_operations::write. */
nethernet_status nethernet_byte_stream_write(nethernet_byte_stream stream, const void *data, size_t size);

/** @brief Closes at once. */
void nethernet_byte_stream_close(nethernet_byte_stream stream);

/** @brief Sends what is queued, then closes. */
void nethernet_byte_stream_close_after_flush(nethernet_byte_stream stream);

#endif /* NETHERNET_PLATFORM_NET_BYTE_STREAM_BYTE_STREAM_H */
