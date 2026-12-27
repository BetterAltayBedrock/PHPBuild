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
 * @file test_connection.c
 * @brief End-to-end tests of two NetherNet connections over a simulated UDP network.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "security/crypto/certificate.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "transport/connection/connection.h"
#include "counting_allocator.h"
#include "unity.h"

enum { flight_capacity = 4096, received_capacity = 512, datagram_limit = 2048 };

typedef struct flight {
    uint64_t due_ms;
    int target;
    nethernet_address source;
    size_t size;
    uint8_t data[datagram_limit];
} flight;

typedef struct received {
    nethernet_channel channel;
    size_t size;
    uint32_t first_word;
    uint8_t last_byte;
} received;

typedef struct peer {
    int index;
    nethernet_address address;
    nethernet_certificate *certificate;
    nethernet_dtls_profile *profile;
    nethernet_connection *connection;
    received messages[received_capacity];
    size_t message_count;
    int open_count;
    int closed_count;
    int writable_count;
    nethernet_close_reason reason;
} peer;

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_hmac_key cookie_key;
static peer peers[2];
static flight flights[flight_capacity];
static size_t flight_count;
static uint64_t now_ms;
static unsigned loss_percent;
static bool blackhole;
static uint32_t random_state;

static uint32_t next_random(void)
{
    random_state = (random_state * 1664525u) + 1013904223u;

    return random_state >> 8;
}

static void send_datagram(void *context, const nethernet_ice_path path, const nethernet_address *destination,
                          const uint8_t *data, const size_t size)
{
    const peer *self = context;
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_PATH_DIRECT, path);
    const int target = 1 - self->index;
    TEST_ASSERT_LESS_OR_EQUAL_size_t(datagram_limit, size);

    if (blackhole || next_random() % 100 < loss_percent ||
        !nethernet_address_equal(destination, &peers[target].address)) {
        return;
    }

    TEST_ASSERT_LESS_THAN_size_t(flight_capacity, flight_count);
    flight *entry = &flights[flight_count++];
    entry->due_ms = now_ms + 15;
    entry->target = target;
    entry->source = self->address;
    entry->size = size;
    memcpy(entry->data, data, size);
}

static void on_open(void *context)
{
    ((peer *)context)->open_count++;
}

static void on_message(void *context, const nethernet_channel channel, const uint8_t *data, const size_t size)
{
    peer *self = context;
    TEST_ASSERT_LESS_THAN_size_t(received_capacity, self->message_count);
    received *entry = &self->messages[self->message_count++];
    entry->channel = channel;
    entry->size = size;
    entry->first_word = 0;
    entry->last_byte = size > 0 ? data[size - 1] : 0;

    if (size >= 4) {
        memcpy(&entry->first_word, data, 4);
    }
}

static void on_writable(void *context)
{
    ((peer *)context)->writable_count++;
}

static void on_closed(void *context, const nethernet_close_reason reason)
{
    peer *self = context;
    self->closed_count++;
    self->reason = reason;
}

static void create_connection(const int index, const bool offerer)
{
    peer *self = &peers[index];
    const nethernet_connection_config config = {
        .offerer = offerer,
        .dtls_profile = self->profile,
        .local_fingerprint = nethernet_certificate_fingerprint(self->certificate),
        .cookie_key = &cookie_key,
        .local_priority = 2122260223u,
        .send_buffer_limit = 4 * 1024 * 1024,
        .receive_buffer_limit = 1024 * 1024,
        .message_limit = 4 * 1024 * 1024,
        .max_message_size = 262144,
        .handshake_timeout_ms = 15000,
        .close_timeout_ms = 3000,
    };
    const nethernet_connection_callbacks callbacks = {
        .send_datagram = send_datagram,
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = on_writable,
        .on_closed = on_closed,
        .context = self,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_connection_create(&allocator, &config, &callbacks, &self->connection));
}

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_hmac_key_import_sha1(&cookie_key, "connection cookie", 17));
    flight_count = 0;
    now_ms = 10000;
    loss_percent = 0;
    blackhole = false;
    random_state = 99;

    for (int index = 0; index < 2; ++index) {
        peer *self = &peers[index];
        memset(self, 0, sizeof(*self));
        self->index = index;
        self->address = (nethernet_address){
            .family = NETHERNET_ADDRESS_IPV4,
            .port = (uint16_t)(19132 + index),
            .scope_id = 0,
            .ip = {10, 0, 0, (uint8_t)(1 + index)},
        };
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_certificate_create_self_signed(&allocator, &self->certificate));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_dtls_profile_create(&allocator, self->certificate, &self->profile));
    }

    create_connection(0, true);
    create_connection(1, false);
}

void tearDown(void)
{
    for (int index = 0; index < 2; ++index) {
        nethernet_connection_destroy(peers[index].connection);
        nethernet_dtls_profile_destroy(peers[index].profile);
        nethernet_certificate_destroy(peers[index].certificate);
    }

    nethernet_hmac_key_destroy(&cookie_key);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void run_for(const uint64_t duration_ms)
{
    for (const uint64_t end = now_ms + duration_ms; now_ms < end;) {
        ++now_ms;
        size_t index = 0;

        while (index < flight_count) {
            if (flights[index].due_ms > now_ms) {
                ++index;

                continue;
            }

            static flight entry;
            entry = flights[index];
            memmove(&flights[index], &flights[index + 1], (flight_count - index - 1) * sizeof(flight));
            --flight_count;
            nethernet_connection_receive(peers[entry.target].connection, NETHERNET_ICE_PATH_DIRECT, &entry.source,
                                         entry.data, entry.size, now_ms);
        }

        for (int side = 0; side < 2; ++side) {
            nethernet_connection_poll(peers[side].connection, now_ms);
        }
    }
}

static void negotiate(const uint8_t *answer_fingerprint_override)
{
    static char offer[4096];
    static char answer[4096];
    size_t size = 0;
    const nethernet_ice_candidate host0 = {
        .type = NETHERNET_ICE_CANDIDATE_HOST,
        .address = peers[0].address,
        .priority = 2122260223u,
    };
    const nethernet_ice_candidate host1 = {
        .type = NETHERNET_ICE_CANDIDATE_HOST,
        .address = peers[1].address,
        .priority = 2122260223u,
    };
    const nethernet_description offered = {.candidates = &host0, .candidate_count = 1};
    nethernet_description answered = {.candidates = &host1, .candidate_count = 1};
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_INVALID_STATE,
        nethernet_connection_describe(peers[1].connection, &answered, answer, sizeof(answer), &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_connection_describe(peers[0].connection, &offered, offer,
                                                                             sizeof(offer), &size));
    TEST_ASSERT_NOT_NULL(strstr(offer, "a=setup:actpass"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_connection_apply_remote(peers[1].connection, offer, size, now_ms));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE,
                          nethernet_connection_apply_remote(peers[1].connection, offer, size, now_ms));
    answered.identity = "identity";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_connection_describe(peers[1].connection, &answered, answer,
                                                                             sizeof(answer), &size));
    TEST_ASSERT_NOT_NULL(strstr(answer, "a=setup:active"));

    if (answer_fingerprint_override != NULL) {
        char *line = strstr(answer, "a=fingerprint:sha-256 ");
        TEST_ASSERT_NOT_NULL(line);
        line += strlen("a=fingerprint:sha-256 ");
        line[0] = line[0] == '0' ? '1' : '0';
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_connection_apply_remote(peers[0].connection, answer, size, now_ms));
}

static nethernet_status send_numbered(const int side, const nethernet_channel channel, const uint32_t number,
                                      const size_t size)
{
    static uint8_t payload[600 * 1024];
    memset(payload, (int)(number & 0xffu), size);
    memcpy(payload, &number, sizeof(number) < size ? sizeof(number) : size);
    const nethernet_sctp_payload_part parts[2] = {
        {.data = payload, .size = size / 2},
        {.data = payload + (size / 2), .size = size - (size / 2)},
    };

    return nethernet_connection_send(peers[side].connection, channel, parts, 2, now_ms);
}

static void test_connects_and_exchanges_messages_on_both_channels(void)
{
    negotiate(NULL);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, send_numbered(0, NETHERNET_CHANNEL_RELIABLE, 1, 10));
    run_for(2000);
    TEST_ASSERT_EQUAL_INT(1, peers[0].open_count);
    TEST_ASSERT_EQUAL_INT(1, peers[1].open_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CONNECTION_OPEN, nethernet_connection_phase(peers[0].connection));
    TEST_ASSERT_TRUE(
        nethernet_address_equal(&peers[1].address, nethernet_connection_remote_address(peers[0].connection)));

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, NETHERNET_CHANNEL_RELIABLE, 7, 500 * 1024));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, NETHERNET_CHANNEL_RELIABLE, 8, 3));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(1, NETHERNET_CHANNEL_UNRELIABLE, 9, 1200));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(1, NETHERNET_CHANNEL_RELIABLE, 10, 0));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE,
                          send_numbered(1, NETHERNET_CHANNEL_UNRELIABLE, 11, 262144));
    run_for(5000);

    TEST_ASSERT_EQUAL_size_t(2, peers[1].message_count);
    TEST_ASSERT_EQUAL_size_t(500 * 1024, peers[1].messages[0].size);
    TEST_ASSERT_EQUAL_UINT32(7, peers[1].messages[0].first_word);
    TEST_ASSERT_EQUAL_UINT8(7, peers[1].messages[0].last_byte);
    TEST_ASSERT_EQUAL_size_t(3, peers[1].messages[1].size);
    TEST_ASSERT_EQUAL_size_t(2, peers[0].message_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CHANNEL_UNRELIABLE, peers[0].messages[0].channel);
    TEST_ASSERT_EQUAL_UINT32(9, peers[0].messages[0].first_word);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CHANNEL_RELIABLE, peers[0].messages[1].channel);
    TEST_ASSERT_EQUAL_size_t(0, peers[0].messages[1].size);

    nethernet_connection_metrics metrics;
    nethernet_connection_read_metrics(peers[0].connection, &metrics);
    TEST_ASSERT_EQUAL_UINT64(2, metrics.messages_sent);
    TEST_ASSERT_EQUAL_UINT64(2, metrics.messages_received);
    TEST_ASSERT_GREATER_THAN_UINT64(0, metrics.round_trip_ms);

    nethernet_connection_close(peers[0].connection, now_ms);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CONNECTION_CLOSING, nethernet_connection_phase(peers[0].connection));
    run_for(2000);
    TEST_ASSERT_EQUAL_INT(1, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_LOCAL, peers[0].reason);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_REMOTE, peers[1].reason);
}

static void test_reliable_channel_survives_loss(void)
{
    loss_percent = 10;
    negotiate(NULL);
    run_for(8000);
    TEST_ASSERT_EQUAL_INT(1, peers[0].open_count);
    TEST_ASSERT_EQUAL_INT(1, peers[1].open_count);

    for (uint32_t number = 0; number < 100; ++number) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              send_numbered(1, NETHERNET_CHANNEL_RELIABLE, number, 100 + (number * 211)));
    }

    /* Datagram sizes vary with the handshake signatures, so the losses hit different packets in each run; a lost
       retransmission doubles the timeout, hence a long simulated limit. */
    for (uint64_t waited = 0; peers[0].message_count < 100 && waited < 240000; waited += 1000) {
        run_for(1000);
    }

    TEST_ASSERT_EQUAL_size_t(100, peers[0].message_count);

    for (uint32_t number = 0; number < 100; ++number) {
        TEST_ASSERT_EQUAL_UINT32(number, peers[0].messages[number].first_word);
        TEST_ASSERT_EQUAL_size_t(100 + (number * 211), peers[0].messages[number].size);
    }
}

static void test_wrong_fingerprint_is_rejected(void)
{
    negotiate((const uint8_t *)"x");
    run_for(5000);
    TEST_ASSERT_EQUAL_INT(0, peers[0].open_count);
    TEST_ASSERT_EQUAL_INT(1, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_IDENTITY_REJECTED, peers[0].reason);
    run_for(20000);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
}

static void test_unreachable_peer_reports_once(void)
{
    blackhole = true;
    negotiate(NULL);
    run_for(40000);
    TEST_ASSERT_EQUAL_INT(1, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_UNREACHABLE, peers[0].reason);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, send_numbered(0, NETHERNET_CHANNEL_RELIABLE, 1, 10));
}

static void test_failure_and_invalid_input(void)
{
    negotiate(NULL);
    run_for(2000);
    TEST_ASSERT_EQUAL_INT(
        NETHERNET_STATUS_INVALID_ARGUMENT,
        nethernet_connection_send(peers[0].connection, NETHERNET_CHANNEL_RELIABLE, NULL, 1, now_ms));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_connection_add_candidate(peers[0].connection, "candidate:bad", 13));
    const uint8_t junk[3] = {0x50, 1, 2};
    nethernet_connection_receive(peers[0].connection, NETHERNET_ICE_PATH_DIRECT, &peers[1].address, junk,
                                 sizeof(junk), now_ms);
    nethernet_connection_fail(peers[1].connection, NETHERNET_CLOSE_PROTOCOL_VIOLATION);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_PROTOCOL_VIOLATION, peers[1].reason);
    run_for(1000);
    TEST_ASSERT_EQUAL_INT(1, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_REMOTE, peers[0].reason);

    nethernet_connection *other = NULL;
    const nethernet_connection_config config = {false};
    const nethernet_connection_callbacks callbacks = {
        .send_datagram = send_datagram,
        .on_open = on_open,
        .on_message = on_message,
        .on_writable = on_writable,
        .on_closed = on_closed,
        .context = NULL,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_connection_create(&allocator, &config, &callbacks, &other));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_connects_and_exchanges_messages_on_both_channels);
    RUN_TEST(test_reliable_channel_survives_loss);
    RUN_TEST(test_wrong_fingerprint_is_rejected);
    RUN_TEST(test_unreachable_peer_reports_once);
    RUN_TEST(test_failure_and_invalid_input);

    return UNITY_END();
}
