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
 * @file test_tls_stream.c
 * @brief Tests for TLS streams over loopback TCP.
 */

#include <string.h>

#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/tcp_listener/tcp_listener.h"
#include "security/tls/tls_stream.h"
#include "counting_allocator.h"
#include "loop_runner.h"
#include "test_certificates.h"
#include "unity.h"

typedef struct peer {
    nethernet_tls_stream *stream;
    bool connected;
    bool closed;
    nethernet_status reason;
    char received[64];
    size_t received_size;
} peer;

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_event_loop *loop;
static nethernet_tcp_listener *listener;
static nethernet_tls_profile *server_profile;
static nethernet_tls_profile *client_profile;
static peer server;
static peer client;
static bool writes_on_connect;

static void on_connected(void *context)
{
    peer *self = context;
    self->connected = true;

    if (self == &server && writes_on_connect) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tls_stream_write(server.stream, "world", 5));
    }
}

static void on_data(void *context, const uint8_t *data, const size_t size)
{
    peer *self = context;
    memcpy(self->received + self->received_size, data, size);
    self->received_size += size;
}

static void on_closed(void *context, const nethernet_status reason)
{
    peer *self = context;
    self->closed = true;
    self->reason = reason;
    self->stream = NULL;
}

static const nethernet_tcp_stream_events events = {
    .on_connected = on_connected,
    .on_data = on_data,
    .on_closed = on_closed,
};

static void on_accept(void *context, nethernet_tcp_stream *tcp)
{
    (void)context;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_stream_accept(&allocator, server_profile, tcp, &events, &server,
                                                      &server.stream));
}

static bool both_connected(void *context)
{
    (void)context;

    return server.connected && client.connected;
}

static bool received_reply(void *context)
{
    (void)context;

    return client.received_size == 5 && server.received_size == 5;
}

static bool client_closed(void *context)
{
    (void)context;

    return client.closed;
}

static bool server_closed(void *context)
{
    (void)context;

    return server.closed;
}

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    memset(&server, 0, sizeof(server));
    memset(&client, 0, sizeof(client));
    writes_on_connect = false;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &loop));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_profile_create_server(&allocator, test_server_certificate_pem,
                                                              strlen(test_server_certificate_pem), test_server_key_pem,
                                                              strlen(test_server_key_pem), &server_profile));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_profile_create_client(&allocator, test_authority_pem,
                                                              strlen(test_authority_pem), &client_profile));
    const nethernet_address bind = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_listener_open(loop, &bind, 16, on_accept, NULL, &listener));
}

void tearDown(void)
{
    nethernet_tcp_listener_close(listener);
    loop_runner_run_until(loop, client_closed, NULL, 50);
    nethernet_tls_profile_destroy(server_profile);
    nethernet_tls_profile_destroy(client_profile);
    nethernet_event_loop_destroy(loop);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void connect_client(const char *server_name)
{
    nethernet_address remote;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_listener_local_address(listener, &remote));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_stream_connect(&allocator, loop,
                                                       &(nethernet_tls_server){.profile = client_profile,
                                                                               .remote = &remote, .name = server_name},
                                                       &events, &client, &client.stream));
}

static void test_handshake_exchange_and_close(void)
{
    connect_client("localhost");
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, both_connected, NULL, 5000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tls_stream_write(client.stream, "hello", 5));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_byte_stream_write(nethernet_byte_stream_for_tls(server.stream), "world", 5));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, received_reply, NULL, 5000));
    TEST_ASSERT_EQUAL_MEMORY("hello", server.received, 5);
    TEST_ASSERT_EQUAL_MEMORY("world", client.received, 5);

    nethernet_tls_stream_close(client.stream);
    client.stream = NULL;
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, server_closed, NULL, 5000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, server.reason);
}

static int write_ticket(void *context, const mbedtls_ssl_session *session, unsigned char *start,
                        const unsigned char *end, size_t *out_size, uint32_t *out_lifetime)
{
    (void)context;
    (void)session;
    TEST_ASSERT_GREATER_OR_EQUAL_INT(64, (int)(end - start));
    memset(start, 0x5A, 64);
    *out_size = 64;
    *out_lifetime = 3600;

    return 0;
}

static int refuse_ticket(void *context, mbedtls_ssl_session *session, unsigned char *ticket, const size_t size)
{
    (void)context;
    (void)session;
    (void)ticket;
    (void)size;

    return MBEDTLS_ERR_SSL_INVALID_MAC;
}

static bool client_received(void *context)
{
    (void)context;

    return client.received_size == 5;
}

/* The tickets and the first data arrive together, and nothing follows them. */
static void test_data_behind_session_tickets_is_delivered_at_once(void)
{
    mbedtls_ssl_config *config = (mbedtls_ssl_config *)nethernet_tls_profile_config(server_profile);
    mbedtls_ssl_conf_session_tickets_cb(config, write_ticket, refuse_ticket, NULL);
    mbedtls_ssl_conf_new_session_tickets(config, 8);
    writes_on_connect = true;
    connect_client("localhost");
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, client_received, NULL, 2000));
    TEST_ASSERT_EQUAL_MEMORY("world", client.received, 5);

    nethernet_tls_stream_close(client.stream);
    client.stream = NULL;
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, server_closed, NULL, 5000));
}

static void test_wrong_server_name_fails_the_handshake(void)
{
    connect_client("example.org");
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, client_closed, NULL, 5000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_HANDSHAKE_FAILED, client.reason);
    TEST_ASSERT_FALSE(client.connected);
    loop_runner_run_until(loop, server_closed, NULL, 5000);
    TEST_ASSERT_TRUE(server.closed);
}

static void test_refused_connection_keeps_its_reason(void)
{
    nethernet_address remote;
    nethernet_tcp_listener *closed_listener = NULL;
    const nethernet_address bind = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0, .ip = {127, 0, 0, 1}};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tcp_listener_open(loop, &bind, 1, on_accept, NULL, &closed_listener));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_tcp_listener_local_address(closed_listener, &remote));
    nethernet_tcp_listener_close(closed_listener);
    loop_runner_run_until(loop, client_closed, NULL, 50);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_tls_stream_connect(&allocator, loop,
                                                       &(nethernet_tls_server){.profile = client_profile,
                                                                               .remote = &remote, .name = "localhost"},
                                                       &events, &client, &client.stream));
    TEST_ASSERT_TRUE(loop_runner_run_until(loop, client_closed, NULL, 10000));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CONNECTION_REFUSED, client.reason);
    TEST_ASSERT_FALSE(client.connected);
}

/* 192.0.2.0/24 is reserved for documentation: nothing answers there, so the connection stays in progress. */
static void test_closing_while_connecting_gives_the_connection_up(void)
{
    const nethernet_address silent = {.family = NETHERNET_ADDRESS_IPV4, .port = 443, .ip = {192, 0, 2, 1}};
    const nethernet_tls_server target = {.profile = client_profile, .remote = &silent, .name = "localhost"};
    nethernet_event_loop *own_loop = NULL;
    nethernet_tls_stream *stream = NULL;

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_event_loop_create(&allocator, &own_loop));

    /* A machine without a network refuses at once, which leaves nothing to give up. */
    if (nethernet_tls_stream_connect(&allocator, own_loop, &target, &events, &client, &stream) ==
        NETHERNET_STATUS_OK) {
        nethernet_tls_stream_close(stream);
    }

    const uint64_t before = nethernet_monotonic_clock_now_ms();

    nethernet_event_loop_destroy(own_loop);
    TEST_ASSERT_LESS_THAN_UINT64(1000, nethernet_monotonic_clock_now_ms() - before);
}

static void test_profiles_reject_bad_pem(void)
{
    nethernet_tls_profile *profile = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_tls_profile_create_server(&allocator, "nope", 4, test_server_key_pem,
                                                              strlen(test_server_key_pem), &profile));
    TEST_ASSERT_NULL(profile);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_tls_profile_create_server(&allocator, test_server_certificate_pem,
                                                              strlen(test_server_certificate_pem), "nope", 4,
                                                              &profile));
    TEST_ASSERT_TRUE(nethernet_tls_profile_is_server(server_profile));
    TEST_ASSERT_FALSE(nethernet_tls_profile_is_server(client_profile));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_handshake_exchange_and_close);
    RUN_TEST(test_data_behind_session_tickets_is_delivered_at_once);
    RUN_TEST(test_wrong_server_name_fails_the_handshake);
    RUN_TEST(test_refused_connection_keeps_its_reason);
    RUN_TEST(test_closing_while_connecting_gives_the_connection_up);
    RUN_TEST(test_profiles_reject_bad_pem);

    return UNITY_END();
}
