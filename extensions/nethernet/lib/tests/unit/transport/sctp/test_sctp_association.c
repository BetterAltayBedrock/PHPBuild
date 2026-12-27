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
 * @file test_sctp_association.c
 * @brief Tests for the SCTP association over a simulated lossy link.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "core/encoding/crc32c.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "transport/sctp/sctp_association.h"
#include "transport/sctp/sctp_association_record.h"
#include "transport/sctp/sctp_constants.h"
#include "counting_allocator.h"
#include "unity.h"

enum { link_capacity = 4096, message_capacity = 4096, peer_count = 2, latency_ms = 10 };

typedef struct link_packet {
    uint64_t due_ms;
    size_t size;
    uint8_t data[NETHERNET_SCTP_PACKET_LIMIT];
} link_packet;

typedef struct received_message {
    uint16_t stream;
    uint32_t ppid;
    size_t size;
    uint32_t first_word;
} received_message;

typedef struct test_peer {
    nethernet_sctp_association *association;
    int index;
    link_packet *inbox;
    size_t inbox_count;
    received_message *messages;
    size_t message_count;
    nethernet_sctp_state last_state;
    nethernet_status last_reason;
    int closed_count;
    int established_count;
    uint16_t reset_streams[8];
    size_t reset_count;
    int writable_count;
    bool reset_back;
    size_t sent_packets;
} test_peer;

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_hmac_key cookie_key;
static test_peer peers[peer_count];
static uint64_t now_ms;
static unsigned loss_percent;
static bool link_down;
static uint32_t random_state;

static uint32_t next_random(void)
{
    random_state = (random_state * 1103515245u) + 12345u;

    return random_state >> 16;
}

static void peer_send(void *context, const uint8_t *data, const size_t size)
{
    test_peer *self = context;
    test_peer *other = &peers[1 - self->index];
    ++self->sent_packets;
    TEST_ASSERT_LESS_OR_EQUAL_size_t(NETHERNET_SCTP_PACKET_LIMIT, size);

    if (link_down || next_random() % 100 < loss_percent) {
        return;
    }

    TEST_ASSERT_LESS_THAN_size_t(link_capacity, other->inbox_count);
    link_packet *packet = &other->inbox[other->inbox_count++];
    packet->due_ms = now_ms + latency_ms + (next_random() % 3);
    packet->size = size;
    memcpy(packet->data, data, size);
}

static void peer_message(void *context, const uint16_t stream, const uint32_t ppid, const uint8_t *data,
                         const size_t size)
{
    test_peer *self = context;
    TEST_ASSERT_LESS_THAN_size_t(message_capacity, self->message_count);
    received_message *message = &self->messages[self->message_count++];
    message->stream = stream;
    message->ppid = ppid;
    message->size = size;
    message->first_word = 0;

    if (size >= 4) {
        memcpy(&message->first_word, data, 4);
    }
}

static void peer_state(void *context, const nethernet_sctp_state state, const nethernet_status reason)
{
    test_peer *self = context;
    self->last_state = state;
    self->last_reason = reason;
    self->closed_count += state == NETHERNET_SCTP_STATE_CLOSED ? 1 : 0;
    self->established_count += state == NETHERNET_SCTP_STATE_ESTABLISHED ? 1 : 0;
}

static void peer_stream_reset(void *context, const uint16_t stream)
{
    test_peer *self = context;
    TEST_ASSERT_LESS_THAN_size_t(8, self->reset_count);
    self->reset_streams[self->reset_count++] = stream;

    if (self->reset_back) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_sctp_association_reset_stream(self->association, stream, now_ms));
    }
}

static void peer_writable(void *context)
{
    test_peer *self = context;
    ++self->writable_count;
}

static nethernet_sctp_config default_config(const bool initiate)
{
    return (nethernet_sctp_config){
        .initiate = initiate,
        .send_buffer_limit = 1024 * 1024,
        .receive_buffer_limit = 256 * 1024,
        .max_message_size = 256 * 1024,
        .max_incoming_size = 256 * 1024,
    };
}

static void create_peer(const int index, const nethernet_sctp_config *config)
{
    test_peer *peer = &peers[index];
    const nethernet_sctp_association_callbacks callbacks = {
        .send = peer_send,
        .on_message = peer_message,
        .on_state = peer_state,
        .on_stream_reset = peer_stream_reset,
        .on_writable = peer_writable,
        .context = peer,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_sctp_association_create(&allocator, &cookie_key, config, &callbacks,
                                                            &peer->association));
}

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_hmac_key_import_sha1(&cookie_key, "association cookie key", 22));
    static link_packet inboxes[peer_count][link_capacity];
    static received_message messages[peer_count][message_capacity];

    for (int index = 0; index < peer_count; ++index) {
        peers[index] = (test_peer){.index = index, .inbox = inboxes[index], .messages = messages[index]};
    }

    now_ms = 1000;
    loss_percent = 0;
    link_down = false;
    random_state = 7;
}

void tearDown(void)
{
    for (int index = 0; index < peer_count; ++index) {
        nethernet_sctp_association_destroy(peers[index].association);
    }

    nethernet_hmac_key_destroy(&cookie_key);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static void deliver_due(test_peer *peer)
{
    size_t index = 0;

    while (index < peer->inbox_count) {
        if (peer->inbox[index].due_ms > now_ms) {
            ++index;

            continue;
        }

        static link_packet packet;
        packet = peer->inbox[index];
        memmove(&peer->inbox[index], &peer->inbox[index + 1], (peer->inbox_count - index - 1) * sizeof(link_packet));
        --peer->inbox_count;
        nethernet_sctp_association_receive(peer->association, packet.data, packet.size, now_ms);
    }
}

static void run_for(const uint64_t duration_ms)
{
    const uint64_t end = now_ms + duration_ms;

    while (now_ms < end) {
        ++now_ms;

        for (int index = 0; index < peer_count; ++index) {
            deliver_due(&peers[index]);
            nethernet_sctp_association_poll(peers[index].association, now_ms);
        }
    }
}

static void connect_pair(const bool both_initiate)
{
    const nethernet_sctp_config client = default_config(true);
    const nethernet_sctp_config server = default_config(both_initiate);
    create_peer(0, &client);
    create_peer(1, &server);
    nethernet_sctp_association_start(peers[0].association, now_ms);
    nethernet_sctp_association_start(peers[1].association, now_ms);
    run_for(200);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_STATE_ESTABLISHED, nethernet_sctp_association_state(peers[0].association));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_STATE_ESTABLISHED, nethernet_sctp_association_state(peers[1].association));
    TEST_ASSERT_EQUAL_INT(1, peers[0].established_count);
    TEST_ASSERT_EQUAL_INT(1, peers[1].established_count);
}

static nethernet_status send_numbered(const int from, const uint16_t stream, const uint32_t number, const size_t size,
                                      const nethernet_sctp_send_options *options)
{
    static uint8_t payload[(256 * 1024) + 1];
    memset(payload, (int)(number & 0xffu), size);
    memcpy(payload, &number, sizeof(number));

    return nethernet_sctp_association_send(peers[from].association, stream, 53, payload, size, options, now_ms);
}

static const nethernet_sctp_send_options reliable = {
    .unordered = false,
    .max_retransmissions = UINT16_MAX,
    .lifetime_ms = 0,
};
static const nethernet_sctp_send_options unreliable = {.unordered = true, .max_retransmissions = 0, .lifetime_ms = 0};

static void test_handshake_and_bidirectional_messages(void)
{
    connect_pair(false);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, 1, 10, &reliable));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(1, 1, 2, 3000, &reliable));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, 3, 200 * 1024, &reliable));
    run_for(2000);
    TEST_ASSERT_EQUAL_size_t(2, peers[1].message_count);
    TEST_ASSERT_EQUAL_UINT32(1, peers[1].messages[0].first_word);
    TEST_ASSERT_EQUAL_size_t(200 * 1024, peers[1].messages[1].size);
    TEST_ASSERT_EQUAL_UINT32(3, peers[1].messages[1].first_word);
    TEST_ASSERT_EQUAL_size_t(1, peers[0].message_count);
    TEST_ASSERT_EQUAL_UINT16(1, peers[0].messages[0].stream);
    TEST_ASSERT_EQUAL_size_t(3000, peers[0].messages[0].size);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_sctp_association_buffered_bytes(peers[0].association));
}

static void put_u16be(uint8_t *out, const uint32_t value)
{
    out[0] = (uint8_t)(value >> 8);
    out[1] = (uint8_t)value;
}

static void put_u32be(uint8_t *out, const uint32_t value)
{
    put_u16be(out, value >> 16);
    put_u16be(out + 2, value);
}

/* The game client sizes its packets by its path MTU, above NETHERNET_SCTP_PACKET_LIMIT: such a packet is taken. */
static void test_packets_above_the_send_limit_deliver_their_data(void)
{
    enum { payload_size = 1172, packet_size = 12 + 16 + payload_size };
    static uint8_t packet[packet_size];
    test_peer *const receiver = &peers[1];

    connect_pair(false);

    const size_t before = receiver->message_count;
    nethernet_sctp_receive_counters counters;

    nethernet_sctp_association_read_receive_counters(receiver->association, &counters);
    memset(packet, 0x33, sizeof(packet));
    put_u16be(packet, NETHERNET_SCTP_PORT);
    put_u16be(packet + 2, NETHERNET_SCTP_PORT);
    put_u32be(packet + 4, receiver->association->local_tag);
    put_u32be(packet + 8, 0);
    packet[12] = NETHERNET_SCTP_CHUNK_DATA;
    packet[13] = 0x07; /* Unordered, first and last fragment. */
    put_u16be(packet + 14, 16 + payload_size);
    put_u32be(packet + 16, receiver->association->tracker.cumulative_tsn + 1U);
    put_u16be(packet + 20, 0);
    put_u16be(packet + 22, 0);
    put_u32be(packet + 24, 53);

    const uint32_t checksum = nethernet_crc32c_compute(packet, sizeof(packet));

    /* The checksum is stored little-endian. */
    packet[8] = (uint8_t)checksum;
    packet[9] = (uint8_t)(checksum >> 8);
    packet[10] = (uint8_t)(checksum >> 16);
    packet[11] = (uint8_t)(checksum >> 24);
    nethernet_sctp_association_receive(receiver->association, packet, sizeof(packet), now_ms);
    TEST_ASSERT_EQUAL_size_t(before + 1, receiver->message_count);
    TEST_ASSERT_EQUAL_size_t(payload_size, receiver->messages[before].size);
    TEST_ASSERT_EQUAL_UINT32(53, receiver->messages[before].ppid);

    nethernet_sctp_receive_counters after;

    nethernet_sctp_association_read_receive_counters(receiver->association, &after);
    TEST_ASSERT_EQUAL_UINT64(counters.packets + 1, after.packets);
    TEST_ASSERT_EQUAL_UINT64(counters.data_chunks + 1, after.data_chunks);
    TEST_ASSERT_EQUAL_UINT64(counters.data_bytes + payload_size, after.data_bytes);
    TEST_ASSERT_EQUAL_size_t(0, after.reassembly_bytes);
}

static void test_simultaneous_initiation_converges(void)
{
    connect_pair(true);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(1, 0, 9, 100, &reliable));
    run_for(100);
    TEST_ASSERT_EQUAL_size_t(1, peers[0].message_count);
}

static void test_reliable_ordered_delivery_survives_loss(void)
{
    connect_pair(false);
    loss_percent = 20;

    for (uint32_t number = 0; number < 300; ++number) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, number, 50 + (number * 7 % 3000), &reliable));
    }

    run_for(30000);
    TEST_ASSERT_EQUAL_size_t(300, peers[1].message_count);

    for (uint32_t number = 0; number < 300; ++number) {
        TEST_ASSERT_EQUAL_UINT32(number, peers[1].messages[number].first_word);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_STATE_ESTABLISHED, nethernet_sctp_association_state(peers[0].association));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_sctp_association_buffered_bytes(peers[0].association));
}

static void test_unreliable_messages_never_stall_the_association(void)
{
    connect_pair(false);
    loss_percent = 30;

    for (uint32_t number = 0; number < 200; ++number) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 1, number, 100 + (number % 2500), &unreliable));
        run_for(5);
    }

    loss_percent = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, 1000, 10, &reliable));
    run_for(5000);
    TEST_ASSERT_GREATER_THAN_size_t(50, peers[1].message_count);
    TEST_ASSERT_LESS_THAN_size_t(201, peers[1].message_count);
    TEST_ASSERT_EQUAL_UINT32(1000, peers[1].messages[peers[1].message_count - 1].first_word);
    TEST_ASSERT_EQUAL_size_t(0, nethernet_sctp_association_buffered_bytes(peers[0].association));
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_STATE_ESTABLISHED, nethernet_sctp_association_state(peers[1].association));
}

static void test_partially_reliable_lifetime_abandons_old_messages(void)
{
    connect_pair(false);
    link_down = true;
    const nethernet_sctp_send_options timed = {.unordered = false, .max_retransmissions = UINT16_MAX,
                                               .lifetime_ms = 50};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 2, 1, 100, &timed));
    run_for(300);
    link_down = false;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 2, 2, 100, &reliable));
    run_for(3000);
    TEST_ASSERT_EQUAL_size_t(1, peers[1].message_count);
    TEST_ASSERT_EQUAL_UINT32(2, peers[1].messages[0].first_word);
}

static void test_stream_reset_round_trip(void)
{
    connect_pair(false);
    peers[1].reset_back = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 3, 1, 10, &reliable));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(1, 3, 2, 10, &reliable));
    run_for(100);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_sctp_association_reset_stream(peers[0].association, 3, now_ms));
    run_for(300);
    TEST_ASSERT_EQUAL_size_t(1, peers[1].reset_count);
    TEST_ASSERT_EQUAL_UINT16(3, peers[1].reset_streams[0]);
    TEST_ASSERT_EQUAL_size_t(1, peers[0].reset_count);
    TEST_ASSERT_EQUAL_UINT16(3, peers[0].reset_streams[0]);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 3, 3, 10, &reliable));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(1, 3, 4, 10, &reliable));
    run_for(100);
    TEST_ASSERT_EQUAL_size_t(2, peers[1].message_count);
    TEST_ASSERT_EQUAL_UINT32(3, peers[1].messages[1].first_word);
    TEST_ASSERT_EQUAL_size_t(2, peers[0].message_count);
}

static void test_graceful_shutdown_closes_both_sides(void)
{
    connect_pair(false);
    loss_percent = 25;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, 5, 20000, &reliable));
    nethernet_sctp_association_shutdown(peers[0].association, now_ms);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, send_numbered(0, 0, 6, 10, &reliable));
    run_for(20000);
    TEST_ASSERT_EQUAL_size_t(1, peers[1].message_count);
    TEST_ASSERT_EQUAL_INT(1, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, peers[0].last_reason);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, peers[1].last_reason);
}

static void test_abort_resets_the_peer(void)
{
    connect_pair(false);
    nethernet_sctp_association_abort(peers[0].association);
    run_for(50);
    TEST_ASSERT_EQUAL_INT(0, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CONNECTION_RESET, peers[1].last_reason);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, send_numbered(1, 0, 1, 10, &reliable));
}

static void test_unreachable_peer_times_out(void)
{
    const nethernet_sctp_config client = default_config(true);
    create_peer(0, &client);
    create_peer(1, &client);
    link_down = true;
    nethernet_sctp_association_start(peers[0].association, now_ms);
    run_for(120000);
    TEST_ASSERT_EQUAL_INT(1, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_TIMED_OUT, peers[0].last_reason);
}

static void test_lost_link_times_out_established_associations(void)
{
    connect_pair(false);
    link_down = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, 1, 10, &reliable));
    run_for(120000);
    TEST_ASSERT_EQUAL_INT(1, peers[0].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_TIMED_OUT, peers[0].last_reason);
    run_for(300000);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_TIMED_OUT, peers[1].last_reason);
}

static void test_send_buffer_limit_and_writable_notification(void)
{
    nethernet_sctp_config client = default_config(true);
    const nethernet_sctp_config server = default_config(false);
    client.send_buffer_limit = 16 * 1024;
    create_peer(0, &client);
    create_peer(1, &server);
    nethernet_sctp_association_start(peers[0].association, now_ms);
    run_for(100);
    uint32_t number = 0;

    while (send_numbered(0, 0, number, 1000, &reliable) == NETHERNET_STATUS_OK) {
        ++number;
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_WOULD_BLOCK, send_numbered(0, 0, number, 1000, &reliable));
    run_for(500);
    TEST_ASSERT_EQUAL_INT(1, peers[0].writable_count);
    TEST_ASSERT_EQUAL_size_t(number, peers[1].message_count);
}

static void test_invalid_input_is_rejected_or_ignored(void)
{
    connect_pair(false);
    nethernet_sctp_association *association = peers[0].association;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_sctp_association_send(association, 0, 51, "x", 0, &reliable, now_ms));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE, send_numbered(0, 0, 1, (256 * 1024) + 1, &reliable));

    uint8_t garbage[64];

    for (size_t index = 0; index < sizeof(garbage); ++index) {
        garbage[index] = (uint8_t)next_random();
    }

    nethernet_sctp_association_receive(association, garbage, sizeof(garbage), now_ms);
    nethernet_sctp_association_receive(association, garbage, 3, now_ms);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_STATE_ESTABLISHED, nethernet_sctp_association_state(association));

    const nethernet_sctp_config config = default_config(true);
    nethernet_sctp_association_callbacks callbacks = {
        .send = peer_send,
        .on_message = peer_message,
        .on_state = peer_state,
        .on_stream_reset = NULL,
        .on_writable = peer_writable,
        .context = NULL,
    };
    nethernet_sctp_association *other = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_sctp_association_create(&allocator, &cookie_key, &config, &callbacks, &other));
    TEST_ASSERT_NULL(other);
    counter.allowed = 0;
    callbacks.on_stream_reset = peer_stream_reset;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY,
                          nethernet_sctp_association_create(&allocator, &cookie_key, &config, &callbacks, &other));
    counter.allowed = SIZE_MAX;
}

/* Packet of a peer that the tests write by hand. */
typedef struct crafted_packet {
    size_t size;
    uint8_t data[2048];
} crafted_packet;

static crafted_packet crafted;

static void crafted_begin(const test_peer *receiver)
{
    memset(&crafted, 0, sizeof(crafted));
    put_u16be(crafted.data, NETHERNET_SCTP_PORT);
    put_u16be(crafted.data + 2, NETHERNET_SCTP_PORT);
    put_u32be(crafted.data + 4, receiver->association->local_tag);
    crafted.size = NETHERNET_SCTP_COMMON_HEADER_SIZE;
}

/* Appends a chunk with a value of zeros and returns the value. */
static uint8_t *crafted_chunk(const uint8_t type, const unsigned flags, const size_t value_size)
{
    const size_t length = NETHERNET_SCTP_CHUNK_HEADER_SIZE + value_size;
    TEST_ASSERT_LESS_OR_EQUAL_size_t(sizeof(crafted.data) - crafted.size, length + 3);
    uint8_t *chunk = crafted.data + crafted.size;
    chunk[0] = type;
    chunk[1] = (uint8_t)flags;
    put_u16be(chunk + 2, (uint32_t)length);
    crafted.size += (length + 3) & ~(size_t)3;

    return chunk + NETHERNET_SCTP_CHUNK_HEADER_SIZE;
}

static void crafted_deliver(const test_peer *receiver)
{
    const uint32_t checksum = nethernet_crc32c_compute(crafted.data, crafted.size);
    crafted.data[8] = (uint8_t)checksum;
    crafted.data[9] = (uint8_t)(checksum >> 8);
    crafted.data[10] = (uint8_t)(checksum >> 16);
    crafted.data[11] = (uint8_t)(checksum >> 24);
    nethernet_sctp_association_receive(receiver->association, crafted.data, crafted.size, now_ms);
}

static void deliver_data(const test_peer *receiver, const uint32_t tsn, const uint16_t ssn, const unsigned flags,
                         const size_t payload_size)
{
    crafted_begin(receiver);
    uint8_t *value = crafted_chunk(NETHERNET_SCTP_CHUNK_DATA, flags,
                                   NETHERNET_SCTP_DATA_HEADER_SIZE - NETHERNET_SCTP_CHUNK_HEADER_SIZE + payload_size);
    put_u32be(value, tsn);
    put_u16be(value + 6, ssn);
    put_u32be(value + 8, 53);
    crafted_deliver(receiver);
}

/* Sends the start of a message and then fragments that never end it, and returns how many were taken. */
static size_t deliver_endless_message(const test_peer *receiver, const size_t fragment_size, const size_t attempts,
                                      size_t *peak_bytes)
{
    uint32_t tsn = receiver->association->tracker.cumulative_tsn + 1;
    size_t taken = 0;
    link_down = true;

    while (taken < attempts && receiver->closed_count == 0) {
        deliver_data(receiver, tsn++, 0, taken == 0 ? NETHERNET_SCTP_DATA_FLAG_BEGIN : 0, fragment_size);
        *peak_bytes = counter.live_bytes > *peak_bytes ? counter.live_bytes : *peak_bytes;
        ++taken;
    }

    return taken;
}

static void test_message_without_end_closes_the_association(void)
{
    connect_pair(false);
    const nethernet_sctp_config config = default_config(false);
    const size_t before = counter.live_bytes;
    size_t peak = 0;
    deliver_endless_message(&peers[1], 1000, 4000, &peak);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED, peers[1].last_reason);
    TEST_ASSERT_LESS_THAN_size_t(config.receive_buffer_limit + config.max_incoming_size + (256 * 1024), peak - before);
}

static void test_tiny_fragments_without_end_close_the_association(void)
{
    connect_pair(false);
    const size_t before = counter.live_bytes;
    size_t peak = 0;
    const size_t taken = deliver_endless_message(&peers[1], 1, 20000, &peak);
    TEST_ASSERT_EQUAL_INT(1, peers[1].closed_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED, peers[1].last_reason);
    TEST_ASSERT_LESS_OR_EQUAL_size_t((2 * NETHERNET_SCTP_REASSEMBLY_FRAGMENT_LIMIT) + 1, taken);
    TEST_ASSERT_LESS_THAN_size_t(512 * 1024, peak - before);
}

static void test_largest_message_survives_loss(void)
{
    connect_pair(false);
    loss_percent = 20;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, 1, 256 * 1024, &reliable));

    for (uint32_t number = 2; number < 100; ++number) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, number, 200, &reliable));
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_numbered(0, 0, 100, 256 * 1024, &reliable));
    run_for(60000);
    TEST_ASSERT_EQUAL_size_t(100, peers[1].message_count);
    TEST_ASSERT_EQUAL_size_t(256 * 1024, peers[1].messages[0].size);
    TEST_ASSERT_EQUAL_size_t(256 * 1024, peers[1].messages[99].size);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_STATE_ESTABLISHED, nethernet_sctp_association_state(peers[1].association));
}

/* A burst of small messages behind a lost fragment uses up the fragments that may be held out of order. */
static void test_gap_in_a_large_message_can_be_filled_with_the_buffer_full(void)
{
    enum { first_part = 200 };
    connect_pair(false);
    test_peer *receiver = &peers[1];
    const uint32_t first_tsn = receiver->association->tracker.cumulative_tsn + 1;
    link_down = true;

    for (uint32_t index = 0; index < first_part; ++index) {
        deliver_data(receiver, first_tsn + index, 0, index == 0 ? NETHERNET_SCTP_DATA_FLAG_BEGIN : 0, 100);
    }

    nethernet_sctp_receive_counters counters = {0};

    for (uint32_t index = 1; counters.refused_chunks == 0; ++index) {
        deliver_data(receiver, first_tsn + first_part + index, (uint16_t)index,
                     NETHERNET_SCTP_DATA_FLAG_BEGIN | NETHERNET_SCTP_DATA_FLAG_END, 1);
        nethernet_sctp_association_read_receive_counters(receiver->association, &counters);
    }

    TEST_ASSERT_EQUAL_size_t(0, receiver->message_count);
    deliver_data(receiver, first_tsn + first_part, 0, NETHERNET_SCTP_DATA_FLAG_END, 100);
    TEST_ASSERT_EQUAL_INT(0, receiver->closed_count);
    TEST_ASSERT_EQUAL_size_t((first_part + 1) * 100, receiver->messages[0].size);
    TEST_ASSERT_EQUAL_size_t(NETHERNET_SCTP_REASSEMBLY_FRAGMENT_LIMIT - first_part + 1, receiver->message_count);
    nethernet_sctp_association_read_receive_counters(receiver->association, &counters);
    TEST_ASSERT_EQUAL_size_t(0, counters.reassembly_bytes);
}

static size_t replies_to_repeated_chunk(test_peer *receiver, const uint8_t type, const size_t value_size,
                                        const uint8_t *value)
{
    crafted_begin(receiver);

    while (crafted.size + NETHERNET_SCTP_CHUNK_HEADER_SIZE + value_size + 3 < sizeof(crafted.data)) {
        uint8_t *out = crafted_chunk(type, 0, value_size);

        if (value_size > 0) {
            memcpy(out, value, value_size);
        }
    }

    const size_t before = receiver->sent_packets;
    crafted_deliver(receiver);

    return receiver->sent_packets - before;
}

static void test_one_packet_gets_few_replies(void)
{
    enum { unknown_type = 0xfd }; /* Skipped and reported by a receiver that does not know it. */
    static const uint8_t heartbeat[4] = {0, NETHERNET_SCTP_PARAMETER_HEARTBEAT_INFO, 0, 4};
    connect_pair(false);
    test_peer *receiver = &peers[1];
    link_down = true;
    TEST_ASSERT_EQUAL_size_t(NETHERNET_SCTP_REPLIES_PER_PACKET,
                             replies_to_repeated_chunk(receiver, unknown_type, 0, NULL));
    TEST_ASSERT_EQUAL_size_t(NETHERNET_SCTP_REPLIES_PER_PACKET,
                             replies_to_repeated_chunk(receiver, NETHERNET_SCTP_CHUNK_HEARTBEAT, sizeof(heartbeat),
                                                       heartbeat));
    crafted_begin(receiver);
    memcpy(crafted_chunk(NETHERNET_SCTP_CHUNK_HEARTBEAT, 0, sizeof(heartbeat)), heartbeat, sizeof(heartbeat));
    const size_t before = receiver->sent_packets;
    crafted_deliver(receiver);
    TEST_ASSERT_EQUAL_size_t(1, receiver->sent_packets - before);
    TEST_ASSERT_EQUAL_INT(0, receiver->closed_count);
}

static void test_one_packet_applies_one_sack_and_one_forward_tsn(void)
{
    connect_pair(false);
    test_peer *receiver = &peers[1];
    const uint32_t acknowledged = receiver->association->outbound.cumulative_ack;
    const uint32_t received = receiver->association->tracker.cumulative_tsn;
    link_down = true;
    crafted_begin(receiver);

    for (uint32_t index = 1; index <= 3; ++index) {
        uint8_t *sack = crafted_chunk(NETHERNET_SCTP_CHUNK_SACK, 0, 12);
        put_u32be(sack, acknowledged);
        put_u32be(sack + 4, 10000 * index);
        put_u32be(crafted_chunk(NETHERNET_SCTP_CHUNK_FORWARD_TSN, 0, 4), received + index);
    }

    crafted_deliver(receiver);
    TEST_ASSERT_EQUAL_size_t(10000, receiver->association->peer_window);
    TEST_ASSERT_EQUAL_UINT32(received + 1, receiver->association->tracker.cumulative_tsn);
}

static void test_repeated_cookie_echo_gets_few_replies(void)
{
    const nethernet_sctp_config client = default_config(true);
    const nethernet_sctp_config server = default_config(false);
    create_peer(0, &client);
    create_peer(1, &server);
    nethernet_sctp_association_start(peers[0].association, now_ms);

    for (int step = 0; peers[0].association->echo_cookie == NULL; ++step) {
        TEST_ASSERT_LESS_THAN_INT(200, step);
        run_for(1);
    }

    uint8_t cookie[512];
    const size_t cookie_size = peers[0].association->echo_cookie_size;
    TEST_ASSERT_LESS_OR_EQUAL_size_t(sizeof(cookie), cookie_size);
    memcpy(cookie, peers[0].association->echo_cookie, cookie_size);
    run_for(200);
    TEST_ASSERT_EQUAL_INT(NETHERNET_SCTP_STATE_ESTABLISHED, nethernet_sctp_association_state(peers[1].association));
    link_down = true;
    TEST_ASSERT_EQUAL_size_t(NETHERNET_SCTP_REPLIES_PER_PACKET,
                             replies_to_repeated_chunk(&peers[1], NETHERNET_SCTP_CHUNK_COOKIE_ECHO, cookie_size,
                                                       cookie));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_handshake_and_bidirectional_messages);
    RUN_TEST(test_simultaneous_initiation_converges);
    RUN_TEST(test_packets_above_the_send_limit_deliver_their_data);
    RUN_TEST(test_reliable_ordered_delivery_survives_loss);
    RUN_TEST(test_unreliable_messages_never_stall_the_association);
    RUN_TEST(test_partially_reliable_lifetime_abandons_old_messages);
    RUN_TEST(test_stream_reset_round_trip);
    RUN_TEST(test_graceful_shutdown_closes_both_sides);
    RUN_TEST(test_abort_resets_the_peer);
    RUN_TEST(test_unreachable_peer_times_out);
    RUN_TEST(test_lost_link_times_out_established_associations);
    RUN_TEST(test_send_buffer_limit_and_writable_notification);
    RUN_TEST(test_invalid_input_is_rejected_or_ignored);
    RUN_TEST(test_message_without_end_closes_the_association);
    RUN_TEST(test_tiny_fragments_without_end_close_the_association);
    RUN_TEST(test_largest_message_survives_loss);
    RUN_TEST(test_gap_in_a_large_message_can_be_filled_with_the_buffer_full);
    RUN_TEST(test_one_packet_gets_few_replies);
    RUN_TEST(test_one_packet_applies_one_sack_and_one_forward_tsn);
    RUN_TEST(test_repeated_cookie_echo_gets_few_replies);

    return UNITY_END();
}
