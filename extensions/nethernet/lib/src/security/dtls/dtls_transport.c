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
 * @file dtls_transport.c
 * @brief DTLS 1.2 association over an ICE path, without I/O or clocks of its own.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/dtls/dtls_transport.h"

#include <assert.h>
#include <stdalign.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "security/crypto/constant_time.h"

#define DTLS_TRANSPORT_IDENTIFIER "nethernet"

#define DTLS_TRANSPORT_MTU 1200u
/* Towards a relay each record carries a whole datagram of a session plus the TURN framing. */
#define DTLS_TRANSPORT_RELAY_MTU     1400u
#define DTLS_TRANSPORT_READ_CAPACITY 16384u

struct nethernet_dtls_transport {
    nethernet_allocator allocator;
    nethernet_dtls_transport_callbacks callbacks;
    mbedtls_ssl_context ssl;
    nethernet_dtls_role role;
    nethernet_dtls_state state;
    uint8_t remote_fingerprint[NETHERNET_SHA256_SIZE];
    bool pinned;            /* The peer is identified by remote_fingerprint instead of by its chain. */
    size_t plaintext_limit; /* Largest application record. */
    uint64_t now_ms;
    bool timer_armed;
    uint64_t intermediate_ms;
    uint64_t final_ms;
    const uint8_t *pending;
    size_t pending_size;
    bool peer_heard;
};

static int dtls_transport_bio_send(void *context, const unsigned char *data, const size_t size)
{
    const nethernet_dtls_transport *transport = context;
    transport->callbacks.send(transport->callbacks.context, data, size);

    return (int)size;
}

static int dtls_transport_bio_receive(void *context, unsigned char *buffer, const size_t capacity)
{
    nethernet_dtls_transport *transport = context;

    if (transport->pending == NULL) {
        return MBEDTLS_ERR_SSL_WANT_READ;
    }

    /* A datagram is consumed whole; bytes beyond the record buffer are dropped like a truncated datagram. */
    const size_t size = transport->pending_size < capacity ? transport->pending_size : capacity;
    memcpy(buffer, transport->pending, size);
    transport->pending = NULL;
    transport->pending_size = 0;

    return (int)size;
}

static void dtls_transport_set_timer(void *context, const uint32_t intermediate_ms, const uint32_t final_ms)
{
    nethernet_dtls_transport *transport = context;
    transport->timer_armed = final_ms != 0;
    transport->intermediate_ms = transport->now_ms + intermediate_ms;
    transport->final_ms = transport->now_ms + final_ms;
}

static int dtls_transport_get_timer(void *context)
{
    const nethernet_dtls_transport *transport = context;

    if (!transport->timer_armed) {
        return -1;
    }

    if (transport->now_ms >= transport->final_ms) {
        return 2;
    }

    return transport->now_ms >= transport->intermediate_ms ? 1 : 0;
}

/* Allocates a transport and binds it to a configuration; server_name is the host a verifying client expects. */
static nethernet_status dtls_transport_new(const nethernet_allocator *allocator, const mbedtls_ssl_config *config,
                                           const nethernet_dtls_role role, const char *server_name,
                                           const nethernet_dtls_transport_callbacks *callbacks,
                                           nethernet_dtls_transport **out_transport)
{
    *out_transport = NULL;
    nethernet_dtls_transport *transport =
        nethernet_allocate_zeroed(allocator, sizeof(*transport), alignof(nethernet_dtls_transport));

    if (transport == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    transport->allocator = *allocator;
    transport->callbacks = *callbacks;
    transport->role = role;
    transport->state = NETHERNET_DTLS_STATE_HANDSHAKING;
    transport->plaintext_limit = NETHERNET_DTLS_PLAINTEXT_LIMIT;
    mbedtls_ssl_init(&transport->ssl);
    const bool server = role == NETHERNET_DTLS_ROLE_SERVER;
    /* The transport identifier only matters for cookies, which are disabled; mbedtls still needs one. */
    static const unsigned char transport_identifier[] = DTLS_TRANSPORT_IDENTIFIER;

    if (mbedtls_ssl_setup(&transport->ssl, config) != 0 ||
        (server && mbedtls_ssl_set_client_transport_id(&transport->ssl, transport_identifier,
                                                       sizeof(transport_identifier) - 1) != 0) ||
        (!server && mbedtls_ssl_set_hostname(&transport->ssl, server_name) != 0)) {
        nethernet_dtls_transport_destroy(transport);

        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    mbedtls_ssl_set_bio(&transport->ssl, transport, dtls_transport_bio_send, dtls_transport_bio_receive, NULL);
    mbedtls_ssl_set_timer_cb(&transport->ssl, transport, dtls_transport_set_timer, dtls_transport_get_timer);
    mbedtls_ssl_set_mtu(&transport->ssl, DTLS_TRANSPORT_MTU);
    *out_transport = transport;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_dtls_transport_create(const nethernet_allocator *allocator,
                                                 const nethernet_dtls_profile *profile, const nethernet_dtls_role role,
                                                 const uint8_t remote_fingerprint[NETHERNET_SHA256_SIZE],
                                                 const nethernet_dtls_transport_callbacks *callbacks,
                                                 nethernet_dtls_transport **out_transport)
{
    /* The client sets no host name on purpose: the peer is identified by its certificate fingerprint. */
    const nethernet_status status =
        dtls_transport_new(allocator, nethernet_dtls_profile_config(profile, role == NETHERNET_DTLS_ROLE_SERVER), role,
                           NULL, callbacks, out_transport);

    if (status == NETHERNET_STATUS_OK) {
        (*out_transport)->pinned = true;
        memcpy((*out_transport)->remote_fingerprint, remote_fingerprint, NETHERNET_SHA256_SIZE);
    }

    return status;
}

nethernet_status nethernet_dtls_transport_create_for_server(const nethernet_allocator *allocator,
                                                            const nethernet_tls_profile *profile,
                                                            const nethernet_dtls_role role, const char *server_name,
                                                            const nethernet_dtls_transport_callbacks *callbacks,
                                                            nethernet_dtls_transport **out_transport)
{
    *out_transport = NULL;

    if (profile == NULL || !nethernet_tls_profile_is_datagram(profile) ||
        (role == NETHERNET_DTLS_ROLE_CLIENT && server_name == NULL)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const nethernet_status status = dtls_transport_new(allocator, nethernet_tls_profile_config(profile), role,
                                                       server_name, callbacks, out_transport);

    if (status == NETHERNET_STATUS_OK) {
        (*out_transport)->plaintext_limit = NETHERNET_DTLS_RELAY_PLAINTEXT_LIMIT;
        mbedtls_ssl_set_mtu(&(*out_transport)->ssl, DTLS_TRANSPORT_RELAY_MTU);
    }

    return status;
}

void nethernet_dtls_transport_destroy(nethernet_dtls_transport *transport)
{
    if (transport == NULL) {
        return;
    }

    mbedtls_ssl_free(&transport->ssl);
    const nethernet_allocator allocator = transport->allocator;
    nethernet_release(&allocator, transport, sizeof(*transport));
}

static void dtls_transport_finish(nethernet_dtls_transport *transport, const nethernet_dtls_state state,
                                  const nethernet_status reason)
{
    transport->state = state;
    transport->timer_armed = false;
    transport->callbacks.on_state(transport->callbacks.context, state, reason);
}

static bool dtls_transport_peer_matches(const nethernet_dtls_transport *transport)
{
    const mbedtls_x509_crt *peer = mbedtls_ssl_get_peer_cert(&transport->ssl);
    uint8_t fingerprint[NETHERNET_SHA256_SIZE];

    if (!transport->pinned) {
        /* The handshake already verified the chain and the host name against the profile. */

        return true;
    }

    return peer != NULL && nethernet_digest_sha256(peer->raw.p, peer->raw.len, fingerprint) == NETHERNET_STATUS_OK &&
           nethernet_constant_time_equal(fingerprint, transport->remote_fingerprint, NETHERNET_SHA256_SIZE);
}

static void dtls_transport_read_records(nethernet_dtls_transport *transport)
{
    static_assert(DTLS_TRANSPORT_READ_CAPACITY <= 65536u, "record buffer is kept on the stack");
    uint8_t plaintext[DTLS_TRANSPORT_READ_CAPACITY];

    while (transport->state == NETHERNET_DTLS_STATE_CONNECTED) {
        const int result = mbedtls_ssl_read(&transport->ssl, plaintext, sizeof(plaintext));

        if (result > 0) {
            transport->callbacks.on_data(transport->callbacks.context, plaintext, (size_t)result);

            continue;
        }

        if (result == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || result == 0) {
            dtls_transport_finish(transport, NETHERNET_DTLS_STATE_CLOSED, NETHERNET_STATUS_OK);
        } else if (result != MBEDTLS_ERR_SSL_WANT_READ && result != MBEDTLS_ERR_SSL_WANT_WRITE &&
                   result != MBEDTLS_ERR_SSL_TIMEOUT) {
            dtls_transport_finish(transport, NETHERNET_DTLS_STATE_FAILED, NETHERNET_STATUS_CRYPTO_FAILURE);
        }

        break;
    }
}

static void dtls_transport_advance_handshake(nethernet_dtls_transport *transport)
{
    const int result = mbedtls_ssl_handshake(&transport->ssl);

    if (result == MBEDTLS_ERR_SSL_WANT_READ || result == MBEDTLS_ERR_SSL_WANT_WRITE ||
        result == MBEDTLS_ERR_SSL_TIMEOUT) {
        return;
    }

    if (result != 0) {
        dtls_transport_finish(transport, NETHERNET_DTLS_STATE_FAILED, NETHERNET_STATUS_HANDSHAKE_FAILED);

        return;
    }

    if (!dtls_transport_peer_matches(transport)) {
        mbedtls_ssl_close_notify(&transport->ssl);
        dtls_transport_finish(transport, NETHERNET_DTLS_STATE_FAILED, NETHERNET_STATUS_IDENTITY_REJECTED);

        return;
    }

    dtls_transport_finish(transport, NETHERNET_DTLS_STATE_CONNECTED, NETHERNET_STATUS_OK);
}

void nethernet_dtls_transport_start(nethernet_dtls_transport *transport, const uint64_t now_ms)
{
    transport->now_ms = now_ms;

    if (transport->role == NETHERNET_DTLS_ROLE_CLIENT && transport->state == NETHERNET_DTLS_STATE_HANDSHAKING) {
        dtls_transport_advance_handshake(transport);
    }
}

/*
 * Before the handshake ends only plaintext handshake, alert and change-cipher-spec records or records
 * of a later epoch are legitimate. Anything else is discarded here, because the engine would treat
 * it as a fatal protocol error and an off-path sender could abort the handshake with one datagram.
 */
static bool dtls_transport_acceptable_during_handshake(const nethernet_dtls_transport *transport, const uint8_t *data,
                                                       const size_t size)
{
    enum { record_header_size = 13, change_cipher_spec = 20, handshake = 22, client_hello = 1 };

    if (size < record_header_size) {
        return false;
    }

    const bool epoch_zero = data[3] == 0 && data[4] == 0;

    /* A server that has heard nothing yet only accepts a plaintext ClientHello. */
    if (transport->role == NETHERNET_DTLS_ROLE_SERVER && !transport->peer_heard) {
        return epoch_zero && data[0] == handshake && size > record_header_size && data[13] == client_hello;
    }

    return !epoch_zero || (data[0] >= change_cipher_spec && data[0] <= handshake);
}

void nethernet_dtls_transport_receive(nethernet_dtls_transport *transport, const uint8_t *data, const size_t size,
                                      const uint64_t now_ms)
{
    transport->now_ms = now_ms;

    if (transport->state == NETHERNET_DTLS_STATE_HANDSHAKING &&
        !dtls_transport_acceptable_during_handshake(transport, data, size)) {
        return;
    }

    transport->peer_heard = true;

    transport->pending = data;
    transport->pending_size = size;

    if (transport->state == NETHERNET_DTLS_STATE_HANDSHAKING) {
        dtls_transport_advance_handshake(transport);
    }

    if (transport->state == NETHERNET_DTLS_STATE_CONNECTED) {
        dtls_transport_read_records(transport);
    }

    transport->pending = NULL;
    transport->pending_size = 0;
}

uint64_t nethernet_dtls_transport_poll(nethernet_dtls_transport *transport, const uint64_t now_ms)
{
    transport->now_ms = now_ms;

    if (transport->timer_armed && now_ms >= transport->final_ms) {
        if (transport->state == NETHERNET_DTLS_STATE_HANDSHAKING) {
            dtls_transport_advance_handshake(transport);
        } else if (transport->state == NETHERNET_DTLS_STATE_CONNECTED) {
            dtls_transport_read_records(transport);
        }
    }

    return transport->timer_armed ? transport->final_ms : UINT64_MAX;
}

nethernet_status nethernet_dtls_transport_send(nethernet_dtls_transport *transport, const void *data, const size_t size)
{
    if (transport->state != NETHERNET_DTLS_STATE_CONNECTED) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    if (size > transport->plaintext_limit) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    const int result = mbedtls_ssl_write(&transport->ssl, data, size);

    return result == (int)size ? NETHERNET_STATUS_OK : NETHERNET_STATUS_CRYPTO_FAILURE;
}

void nethernet_dtls_transport_close(nethernet_dtls_transport *transport)
{
    if (transport->state == NETHERNET_DTLS_STATE_CONNECTED) {
        mbedtls_ssl_close_notify(&transport->ssl);
    }

    transport->state = NETHERNET_DTLS_STATE_CLOSED;
    transport->timer_armed = false;
}

nethernet_dtls_state nethernet_dtls_transport_state(const nethernet_dtls_transport *transport)
{
    return transport->state;
}
