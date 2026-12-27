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
 * @file test_dtls_transport.c
 * @brief Tests for the DTLS transport: two endpoints joined by in-memory queues and a manual clock.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "security/crypto/crypto_library/crypto_library.h"
#include "security/dtls/dtls_transport.h"
#include "counting_allocator.h"
#include "unity.h"

enum { queue_limit = 64, datagram_limit = 4096 };

typedef struct record_queue {
    uint8_t data[queue_limit][datagram_limit];
    size_t sizes[queue_limit];
    int count;
} record_queue;

typedef struct endpoint {
    nethernet_dtls_transport *transport;
    record_queue *outbox;
    nethernet_dtls_state state;
    nethernet_status reason;
    uint8_t received[2048];
    size_t received_size;
    int drop_next;
} endpoint;

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_certificate *client_certificate;
static nethernet_certificate *server_certificate;
static nethernet_dtls_profile *client_profile;
static nethernet_dtls_profile *server_profile;
static record_queue to_server;
static record_queue to_client;
static endpoint client;
static endpoint server;
static uint64_t now;

static void endpoint_send(void *context, const uint8_t *data, const size_t size)
{
    endpoint *self = context;

    if (self->drop_next > 0) {
        self->drop_next--;

        return;
    }

    TEST_ASSERT_LESS_THAN_INT(queue_limit, self->outbox->count);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(datagram_limit, size);
    memcpy(self->outbox->data[self->outbox->count], data, size);
    self->outbox->sizes[self->outbox->count] = size;
    self->outbox->count++;
}

static void endpoint_on_data(void *context, const uint8_t *data, const size_t size)
{
    endpoint *self = context;
    memcpy(self->received + self->received_size, data, size);
    self->received_size += size;
}

static void endpoint_on_state(void *context, const nethernet_dtls_state state, const nethernet_status reason)
{
    endpoint *self = context;
    self->state = state;
    self->reason = reason;
}

static void endpoint_create(endpoint *self, nethernet_dtls_profile *profile, const nethernet_dtls_role role,
                            const nethernet_certificate *peer_certificate, record_queue *outbox)
{
    memset(self, 0, sizeof(*self));
    self->outbox = outbox;
    const nethernet_dtls_transport_callbacks callbacks = {
        .send = endpoint_send,
        .on_data = endpoint_on_data,
        .on_state = endpoint_on_state,
        .context = self,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_dtls_transport_create(&allocator, profile, role,
                                                          nethernet_certificate_fingerprint(peer_certificate),
                                                          &callbacks, &self->transport));
}

static void deliver(record_queue *queue, endpoint *target)
{
    while (queue->count > 0) {
        static uint8_t datagram[datagram_limit];
        const size_t size = queue->sizes[0];
        memcpy(datagram, queue->data[0], size);
        memmove(queue->data, queue->data + 1, sizeof(queue->data[0]) * (size_t)(queue->count - 1));
        memmove(queue->sizes, queue->sizes + 1, sizeof(queue->sizes[0]) * (size_t)(queue->count - 1));
        queue->count--;
        nethernet_dtls_transport_receive(target->transport, datagram, size, now);
    }
}

static void run_for(const uint64_t duration_ms)
{
    const uint64_t end = now + duration_ms;

    while (now < end) {
        deliver(&to_server, &server);
        deliver(&to_client, &client);
        nethernet_dtls_transport_poll(client.transport, now);
        nethernet_dtls_transport_poll(server.transport, now);
        now += 10;
    }
}

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_certificate_create_self_signed(&allocator, &client_certificate));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_certificate_create_self_signed(&allocator, &server_certificate));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_dtls_profile_create(&allocator, client_certificate, &client_profile));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_dtls_profile_create(&allocator, server_certificate, &server_profile));
    memset(&to_server, 0, sizeof(to_server));
    memset(&to_client, 0, sizeof(to_client));
    now = 5000;
}

void tearDown(void)
{
    nethernet_dtls_transport_destroy(client.transport);
    nethernet_dtls_transport_destroy(server.transport);
    nethernet_dtls_profile_destroy(client_profile);
    nethernet_dtls_profile_destroy(server_profile);
    nethernet_certificate_destroy(client_certificate);
    nethernet_certificate_destroy(server_certificate);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

static void connect_endpoints(void)
{
    endpoint_create(&client, client_profile, NETHERNET_DTLS_ROLE_CLIENT, server_certificate, &to_server);
    endpoint_create(&server, server_profile, NETHERNET_DTLS_ROLE_SERVER, client_certificate, &to_client);
    nethernet_dtls_transport_start(server.transport, now);
    nethernet_dtls_transport_start(client.transport, now);
}

static void test_handshake_and_data_in_both_directions(void)
{
    connect_endpoints();
    run_for(500);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CONNECTED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CONNECTED, server.state);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_dtls_transport_send(client.transport, "hello server", 12));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_dtls_transport_send(server.transport, "hello client", 12));
    run_for(50);
    TEST_ASSERT_EQUAL_size_t(12, server.received_size);
    TEST_ASSERT_EQUAL_MEMORY("hello server", server.received, 12);
    TEST_ASSERT_EQUAL_MEMORY("hello client", client.received, 12);
}

static void test_lost_flights_are_retransmitted(void)
{
    connect_endpoints();
    client.drop_next = 0;
    server.drop_next = 2;
    run_for(100);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_HANDSHAKING, client.state);
    run_for(5000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CONNECTED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CONNECTED, server.state);
}

static void test_wrong_fingerprint_is_rejected(void)
{
    endpoint_create(&client, client_profile, NETHERNET_DTLS_ROLE_CLIENT, client_certificate, &to_server);
    endpoint_create(&server, server_profile, NETHERNET_DTLS_ROLE_SERVER, client_certificate, &to_client);
    nethernet_dtls_transport_start(server.transport, now);
    nethernet_dtls_transport_start(client.transport, now);
    run_for(500);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_FAILED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_IDENTITY_REJECTED, client.reason);
    TEST_ASSERT_NOT_EQUAL_INT(NETHERNET_DTLS_STATE_CONNECTED, server.state);
}

static void test_close_notify_reaches_the_peer(void)
{
    connect_endpoints();
    run_for(500);
    nethernet_dtls_transport_close(client.transport);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CLOSED, nethernet_dtls_transport_state(client.transport));
    run_for(50);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CLOSED, server.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, server.reason);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, nethernet_dtls_transport_send(client.transport, "x", 1));
}

static void test_garbage_and_misuse_are_harmless(void)
{
    connect_endpoints();
    const uint8_t garbage[] = {0x17, 0xfe, 0xfd, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x09, 0x00, 0x03, 1, 2, 3};
    const uint8_t epoch_zero_data[] = {0x17, 0xfe, 0xfd, 0x00, 0x00, 0, 0, 0, 0, 0, 0x01, 0x00, 0x03, 1, 2, 3};
    nethernet_dtls_transport_receive(server.transport, garbage, sizeof(garbage), now);
    nethernet_dtls_transport_receive(server.transport, epoch_zero_data, sizeof(epoch_zero_data), now);
    nethernet_dtls_transport_receive(server.transport, garbage, 5, now);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, nethernet_dtls_transport_send(client.transport, "x", 1));

    run_for(500);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CONNECTED, server.state);
    nethernet_dtls_transport_receive(server.transport, garbage, sizeof(garbage), now);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DTLS_STATE_CONNECTED, nethernet_dtls_transport_state(server.transport));

    static uint8_t large[NETHERNET_DTLS_PLAINTEXT_LIMIT + 1];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE,
                          nethernet_dtls_transport_send(client.transport, large, sizeof(large)));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_dtls_transport_send(client.transport, large, NETHERNET_DTLS_PLAINTEXT_LIMIT));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_handshake_and_data_in_both_directions);
    RUN_TEST(test_lost_flights_are_retransmitted);
    RUN_TEST(test_wrong_fingerprint_is_rejected);
    RUN_TEST(test_close_notify_reaches_the_peer);
    RUN_TEST(test_garbage_and_misuse_are_harmless);

    return UNITY_END();
}
