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
 * @file tls_stream.c
 * @brief TLS over a TCP stream.
 */

#include "security/tls/tls_stream.h"

#include <string.h>

#include "core/memory/allocation.h"
#include "security/crypto/secure_zero.h"

enum { input_limit = 64 * 1024, plaintext_chunk = 16 * 1024, tcp_queue_limit = 8 * 1024 * 1024 };

struct nethernet_tls_stream {
    const nethernet_allocator *allocator;
    nethernet_tls_profile *profile;
    nethernet_tcp_stream *tcp;
    mbedtls_ssl_context ssl;
    nethernet_tcp_stream_events events;
    void *context;
    uint8_t *input;
    size_t input_offset;
    size_t input_size;
    bool connecting;
    bool established;
    bool finished;
    bool tcp_gone;
    unsigned depth;
};

static void tls_stream_free(nethernet_tls_stream *stream)
{
    mbedtls_ssl_free(&stream->ssl);

    if (stream->input != NULL) {
        nethernet_secure_zero(stream->input, input_limit);
        nethernet_release(stream->allocator, stream->input, input_limit);
    }

    nethernet_tls_profile_destroy(stream->profile);

    nethernet_release(stream->allocator, stream, sizeof(*stream));
}

static int tls_stream_bio_send(void *context, const unsigned char *data, const size_t size)
{
    const nethernet_tls_stream *stream = context;

    if (stream->tcp_gone) {
        return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    }

    return nethernet_tcp_stream_write(stream->tcp, data, size) == NETHERNET_STATUS_OK ? (int)size
                                                                                      : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

static int tls_stream_bio_receive(void *context, unsigned char *data, const size_t size)
{
    nethernet_tls_stream *stream = context;
    const size_t available = stream->input_size - stream->input_offset;

    if (available == 0) {
        return MBEDTLS_ERR_SSL_WANT_READ;
    }

    const size_t count = available < size ? available : size;
    memcpy(data, stream->input + stream->input_offset, count);
    stream->input_offset += count;

    return (int)count;
}

/* Reports the end once; the caller frees the stream when no dispatch is running. */
static void tls_stream_report(nethernet_tls_stream *stream, const nethernet_status reason)
{
    if (stream->finished) {
        return;
    }

    stream->finished = true;

    if (stream->events.on_closed != NULL) {
        stream->events.on_closed(stream->context, reason);
    }
}

static void tls_stream_fail(nethernet_tls_stream *stream, const nethernet_status reason)
{
    if (!stream->tcp_gone) {
        stream->tcp_gone = true;
        nethernet_tcp_stream_close(stream->tcp);
    }

    tls_stream_report(stream, reason);
}

/* The TLS library also asks for more input after a session ticket, with the records behind it still unread: they must
 * not wait for the next arrival, which may be the reset of a server that already answered. */
static bool tls_stream_has_input(const nethernet_tls_stream *stream)
{
    return stream->input_offset < stream->input_size;
}

static void tls_stream_progress(nethernet_tls_stream *stream)
{
    if (!stream->established) {
        const int result = mbedtls_ssl_handshake(&stream->ssl);

        if (result == MBEDTLS_ERR_SSL_WANT_READ || result == MBEDTLS_ERR_SSL_WANT_WRITE) {
            return;
        }

        if (result != 0) {
            tls_stream_fail(stream, NETHERNET_STATUS_HANDSHAKE_FAILED);

            return;
        }

        stream->established = true;

        if (stream->events.on_connected != NULL) {
            stream->events.on_connected(stream->context);
        }
    }

    uint8_t plaintext[plaintext_chunk];

    while (!stream->finished) {
        const int result = mbedtls_ssl_read(&stream->ssl, plaintext, sizeof(plaintext));

        if (result > 0) {
            if (stream->events.on_data != NULL) {
                stream->events.on_data(stream->context, plaintext, (size_t)result);
            }
        } else if (result == MBEDTLS_ERR_SSL_WANT_READ || result == MBEDTLS_ERR_SSL_WANT_WRITE) {
            if (result == MBEDTLS_ERR_SSL_WANT_WRITE || !tls_stream_has_input(stream)) {
                return;
            }
        } else if (result != MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) {
            tls_stream_fail(stream, result == 0 || result == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY
                                        ? NETHERNET_STATUS_CLOSED
                                        : NETHERNET_STATUS_CONNECTION_RESET);
        }
    }
}

static void tls_stream_leave(nethernet_tls_stream *stream)
{
    if (--stream->depth == 0 && stream->finished && stream->tcp_gone) {
        tls_stream_free(stream);
    }
}

static void tls_stream_on_connected(void *context)
{
    nethernet_tls_stream *stream = context;
    stream->connecting = false;
    ++stream->depth;
    tls_stream_progress(stream);
    tls_stream_leave(stream);
}

static void tls_stream_on_data(void *context, const uint8_t *data, const size_t size)
{
    nethernet_tls_stream *stream = context;
    ++stream->depth;

    if (stream->input_offset == stream->input_size) {
        stream->input_offset = 0;
        stream->input_size = 0;
    }

    if (stream->input_offset > 0) {
        memmove(stream->input, stream->input + stream->input_offset, stream->input_size - stream->input_offset);
        stream->input_size -= stream->input_offset;
        stream->input_offset = 0;
    }

    if (size > input_limit - stream->input_size) {
        tls_stream_fail(stream, NETHERNET_STATUS_MESSAGE_TOO_LARGE);
    } else {
        memcpy(stream->input + stream->input_size, data, size);
        stream->input_size += size;
        tls_stream_progress(stream);
    }

    tls_stream_leave(stream);
}

static void tls_stream_on_closed(void *context, const nethernet_status reason)
{
    nethernet_tls_stream *stream = context;
    stream->tcp_gone = true;
    ++stream->depth;
    /* A connection that never opened keeps the reason of the TCP stream, so that callers can try another address. */
    tls_stream_report(stream, stream->established || stream->connecting ? reason : NETHERNET_STATUS_HANDSHAKE_FAILED);
    tls_stream_leave(stream);
}

static const nethernet_tcp_stream_events tls_stream_tcp_events = {
    .on_connected = tls_stream_on_connected,
    .on_data = tls_stream_on_data,
    .on_closed = tls_stream_on_closed,
};

static nethernet_tls_stream *tls_stream_create(const nethernet_allocator *allocator,
                                               const nethernet_tls_profile *profile, const char *server_name,
                                               const nethernet_tcp_stream_events *events, void *context)
{
    nethernet_tls_stream *stream = nethernet_allocate_zeroed(allocator, sizeof(*stream),
                                                             _Alignof(nethernet_tls_stream));

    if (stream == NULL) {
        return NULL;
    }

    stream->allocator = allocator;
    stream->profile = nethernet_tls_profile_share(profile);
    stream->events = *events;
    stream->context = context;
    mbedtls_ssl_init(&stream->ssl);
    stream->input = nethernet_allocate(allocator, input_limit, 1);

    if (stream->input == NULL || mbedtls_ssl_setup(&stream->ssl, nethernet_tls_profile_config(profile)) != 0 ||
        (server_name != NULL && mbedtls_ssl_set_hostname(&stream->ssl, server_name) != 0)) {
        tls_stream_free(stream);

        return NULL;
    }

    mbedtls_ssl_set_bio(&stream->ssl, stream, tls_stream_bio_send, tls_stream_bio_receive, NULL);

    return stream;
}

nethernet_status nethernet_tls_stream_accept(const nethernet_allocator *allocator, const nethernet_tls_profile *profile,
                                             nethernet_tcp_stream *tcp, const nethernet_tcp_stream_events *events,
                                             void *context, nethernet_tls_stream **out_stream)
{
    *out_stream = NULL;
    nethernet_tls_stream *stream = tls_stream_create(allocator, profile, NULL, events, context);

    if (stream == NULL) {
        nethernet_tcp_stream_close(tcp);

        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    stream->tcp = tcp;
    nethernet_tcp_stream_set_queue_limit(tcp, tcp_queue_limit);
    nethernet_tcp_stream_attach(tcp, &tls_stream_tcp_events, stream);
    *out_stream = stream;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tls_stream_connect(const nethernet_allocator *allocator, nethernet_event_loop *loop,
                                              const nethernet_tls_server *server,
                                              const nethernet_tcp_stream_events *events, void *context,
                                              nethernet_tls_stream **out_stream)
{
    const nethernet_tls_profile *profile = server->profile;
    const nethernet_address *remote = server->remote;
    const char *server_name = server->name;
    *out_stream = NULL;

    if (server_name == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_tls_stream *stream = tls_stream_create(allocator, profile, server_name, events, context);

    if (stream == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    const nethernet_status status = nethernet_tcp_stream_connect(loop, remote, &tls_stream_tcp_events, stream,
                                                                 &stream->tcp);

    if (status != NETHERNET_STATUS_OK) {
        tls_stream_free(stream);

        return status;
    }

    nethernet_tcp_stream_set_queue_limit(stream->tcp, tcp_queue_limit);
    stream->connecting = true;
    *out_stream = stream;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_tls_stream_write(nethernet_tls_stream *stream, const void *data, size_t size)
{
    if (!stream->established || stream->finished) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    const uint8_t *bytes = data;

    while (size > 0) {
        const int result = mbedtls_ssl_write(&stream->ssl, bytes, size);

        if (result <= 0) {
            return NETHERNET_STATUS_WOULD_BLOCK;
        }

        bytes += result;
        size -= (size_t)result;
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_tls_stream_close(nethernet_tls_stream *stream)
{
    const bool was_finished = stream->finished;
    stream->finished = true;

    if (!stream->tcp_gone) {
        if (stream->established && !was_finished) {
            mbedtls_ssl_close_notify(&stream->ssl);
        }

        stream->tcp_gone = true;

        /* A connection still being made has nothing to flush, and might take long to fail. */
        if (stream->connecting) {
            nethernet_tcp_stream_close(stream->tcp);
        } else {
            nethernet_tcp_stream_close_after_flush(stream->tcp);
        }
    }

    if (stream->depth == 0) {
        tls_stream_free(stream);
    }
}

static nethernet_status tls_stream_byte_write(void *object, const void *data, const size_t size)
{
    return nethernet_tls_stream_write(object, data, size);
}

static void tls_stream_byte_close(void *object)
{
    nethernet_tls_stream_close(object);
}

nethernet_byte_stream nethernet_byte_stream_for_tls(nethernet_tls_stream *stream)
{
    static const nethernet_byte_stream_operations operations = {
        .write = tls_stream_byte_write,
        .close = tls_stream_byte_close,
        .close_after_flush = tls_stream_byte_close,
    };

    return (nethernet_byte_stream){.operations = &operations, .object = stream};
}
