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
 * @file test_turn_client.c
 * @brief Tests of the TURN codec, the long-term credentials, the peer table and the client against a scripted server.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdint.h>
#include <string.h>

#include "security/crypto/crypto_library/crypto_library.h"
#include "security/crypto/hmac_key.h"
#include "transport/ice/stun_constants.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"
#include "transport/turn/turn_channel_data.h"
#include "transport/turn/turn_client.h"
#include "transport/turn/turn_constants.h"
#include "transport/turn/turn_credentials.h"
#include "transport/turn/turn_peer_table.h"
#include "counting_allocator.h"
#include "unity.h"

/* MD5("alice:example.org:secret"). */
static const uint8_t expected_key[16] = {
    0x54, 0x3e, 0x1a, 0xec, 0x5d, 0x36, 0x14, 0xf0, 0x31, 0x41, 0x65, 0x2d, 0x6a, 0xda, 0x51, 0xb2,
};
static const nethernet_address relayed_address = {
    .family = NETHERNET_ADDRESS_IPV4,
    .port = 50000,
    .scope_id = 0,
    .ip = {198, 51, 100, 10},
};
static const nethernet_address mapped_address = {
    .family = NETHERNET_ADDRESS_IPV4,
    .port = 40000,
    .scope_id = 0,
    .ip = {203, 0, 113, 7},
};
static const nethernet_address peer_one = {.family = NETHERNET_ADDRESS_IPV4, .port = 7000, .scope_id = 0,
                                           .ip = {192, 0, 2, 1}};
static const nethernet_address peer_two = {.family = NETHERNET_ADDRESS_IPV4, .port = 7001, .scope_id = 0,
                                           .ip = {192, 0, 2, 2}};

enum { sent_limit = 256 };

typedef struct sent_datagram {
    uint8_t data[2200];
    size_t size;
} sent_datagram;

static counting_allocator counter;
static nethernet_allocator allocator;
static sent_datagram sent[sent_limit];
static size_t sent_count;
static nethernet_turn_client_state last_state;
static nethernet_status last_reason;
static int state_changes;
static nethernet_address data_peer;
static uint8_t data_bytes[256];
static size_t data_size;
static int data_count;
static nethernet_hmac_key server_key;
static nethernet_turn_client *client;

static void on_send(void *context, const uint8_t *data, const size_t size)
{
    (void)context;
    TEST_ASSERT_TRUE(sent_count < sent_limit);
    TEST_ASSERT_TRUE(size <= sizeof(sent[0].data));
    memcpy(sent[sent_count].data, data, size);
    sent[sent_count].size = size;
    sent_count++;
}

static void on_state(void *context, const nethernet_turn_client_state state, const nethernet_status reason)
{
    (void)context;
    last_state = state;
    last_reason = reason;
    state_changes++;
}

static void on_data(void *context, const nethernet_address *peer, const uint8_t *data, const size_t size)
{
    (void)context;
    data_peer = *peer;
    data_size = size < sizeof(data_bytes) ? size : sizeof(data_bytes);
    memcpy(data_bytes, data, data_size);
    data_count++;
}

static const nethernet_turn_client_callbacks callbacks = {
    .send = on_send,
    .on_state = on_state,
    .on_data = on_data,
    .context = NULL,
};

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    sent_count = 0;
    state_changes = 0;
    data_count = 0;
    client = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_hmac_key_import_sha1(&server_key, expected_key, sizeof(expected_key)));
}

void tearDown(void)
{
    nethernet_turn_client_destroy(client);
    nethernet_hmac_key_destroy(&server_key);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static nethernet_stun_message parse_sent(const size_t index)
{
    nethernet_stun_message message;
    TEST_ASSERT_TRUE(index < sent_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_stun_message_parse(sent[index].data, sent[index].size, &message));

    return message;
}

static nethernet_stun_message last_request(void)
{
    return parse_sent(sent_count - 1);
}

typedef struct reply {
    uint16_t type;
    const uint8_t *transaction_id;
    uint16_t error;
    const char *nonce;
    bool sign;
    bool relayed;
    uint32_t lifetime;
} reply;

static void deliver(const reply *answer, const uint64_t now_ms, const nethernet_status expected)
{
    uint8_t buffer[512];
    nethernet_stun_writer writer;
    size_t size = 0;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), answer->type, answer->transaction_id);

    if (answer->error != 0) {
        nethernet_stun_writer_add_error_code(&writer, answer->error, "Error");
    }

    if (answer->nonce != NULL) {
        nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_REALM, "example.org", 11);
        nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_NONCE, answer->nonce, strlen(answer->nonce));
    }

    if (answer->relayed) {
        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_RELAYED_ADDRESS, &relayed_address);
        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, &mapped_address);
    }

    if (answer->lifetime != 0) {
        nethernet_stun_writer_add_u32(&writer, NETHERNET_TURN_ATTRIBUTE_LIFETIME, answer->lifetime);
    }

    if (answer->sign) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_add_integrity(&writer, &server_key));
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, true, &size));
    TEST_ASSERT_EQUAL_INT(expected, nethernet_turn_client_receive(client, buffer, size, now_ms));
}

static void assert_signed(const nethernet_stun_message *message, const char *nonce)
{
    const uint8_t *value = NULL;
    size_t size = 0;
    TEST_ASSERT_TRUE(nethernet_stun_message_find(message, NETHERNET_STUN_ATTRIBUTE_USERNAME, &value, &size));
    TEST_ASSERT_EQUAL_MEMORY("alice", value, 5);
    TEST_ASSERT_TRUE(nethernet_stun_message_find(message, NETHERNET_TURN_ATTRIBUTE_NONCE, &value, &size));
    TEST_ASSERT_EQUAL_size_t(strlen(nonce), size);
    TEST_ASSERT_EQUAL_MEMORY(nonce, value, size);
    TEST_ASSERT_TRUE(nethernet_stun_message_check_integrity(message, &server_key));
}

/* Creates a client and takes it through the challenge to a ready allocation at time zero. */
static void allocate(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_create(&allocator, "alice", "secret", &callbacks, &client));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_start(client, 0));
    nethernet_stun_message first = last_request();
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_ALLOCATE_REQUEST, first.type);
    const uint8_t *value = NULL;
    size_t size = 0;
    TEST_ASSERT_TRUE(nethernet_stun_message_find(&first, NETHERNET_TURN_ATTRIBUTE_REQUESTED_TRANSPORT, &value, &size));
    TEST_ASSERT_EQUAL_UINT8(NETHERNET_TURN_TRANSPORT_UDP, value[0]);
    TEST_ASSERT_FALSE(nethernet_stun_message_find(&first, NETHERNET_STUN_ATTRIBUTE_MESSAGE_INTEGRITY, &value, &size));

    const reply challenge = {
        .type = NETHERNET_TURN_ALLOCATE_ERROR,
        .transaction_id = first.transaction_id,
        .error = 401,
        .nonce = "n1",
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&challenge, 10, NETHERNET_STATUS_OK);
    nethernet_stun_message second = last_request();
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_ALLOCATE_REQUEST, second.type);
    TEST_ASSERT_TRUE(memcmp(first.transaction_id, second.transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE) != 0);
    assert_signed(&second, "n1");

    const reply granted = {
        .type = NETHERNET_TURN_ALLOCATE_SUCCESS,
        .transaction_id = second.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = true,
        .lifetime = 600,
    };
    deliver(&granted, 20, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_TURN_CLIENT_READY, nethernet_turn_client_state_of(client));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, last_reason);
}

static void test_channel_data_framing(void)
{
    uint8_t buffer[16];
    size_t size = 0;
    uint16_t channel = 0;
    const uint8_t *payload = NULL;
    size_t payload_size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_channel_data_write(0x4001, "abc", 3, buffer, sizeof(buffer), &size));
    TEST_ASSERT_EQUAL_size_t(7, size);
    TEST_ASSERT_TRUE(nethernet_turn_channel_data_is(buffer, size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_channel_data_read(buffer, size, &channel, &payload, &payload_size));
    TEST_ASSERT_EQUAL_HEX16(0x4001, channel);
    TEST_ASSERT_EQUAL_MEMORY("abc", payload, 3);

    static const uint8_t padded[] = {0x40, 0x02, 0x00, 0x01, 'z', 0, 0, 0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_channel_data_read(padded, sizeof(padded), &channel, &payload, &payload_size));
    TEST_ASSERT_EQUAL_size_t(1, payload_size);

    static const uint8_t short_payload[] = {0x40, 0x02, 0x00, 0x09, 'z'};
    static const uint8_t outside[] = {0x50, 0x00, 0x00, 0x00};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_turn_channel_data_read(short_payload, sizeof(short_payload), &channel, &payload,
                                                           &payload_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_turn_channel_data_read(outside, sizeof(outside), &channel, &payload,
                                                           &payload_size));
    TEST_ASSERT_FALSE(nethernet_turn_channel_data_is(buffer, 3));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_turn_channel_data_write(0x3fff, "a", 1, buffer, sizeof(buffer), &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_BUFFER_TOO_SMALL,
                          nethernet_turn_channel_data_write(0x4000, buffer, 13, buffer, sizeof(buffer), &size));
}

static void test_long_term_key_signs_requests(void)
{
    nethernet_turn_credentials credentials;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_credentials_init(&credentials, "alice", "secret"));
    uint8_t buffer[256];
    const uint8_t id[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {1};
    nethernet_stun_writer writer;
    size_t size = 0;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_TURN_REFRESH_REQUEST, id);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, nethernet_turn_credentials_sign(&credentials, &writer));

    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_TURN_ALLOCATE_ERROR, id);
    nethernet_stun_writer_add_error_code(&writer, 401, "Unauthorized");
    nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_REALM, "example.org", 11);
    nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_NONCE, "abc", 3);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, false, &size));
    uint8_t challenge_bytes[256];
    memcpy(challenge_bytes, buffer, size);
    nethernet_stun_message challenge;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_parse(challenge_bytes, size, &challenge));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_credentials_challenge(&credentials, &challenge));

    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_TURN_REFRESH_REQUEST, id);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_credentials_sign(&credentials, &writer));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, true, &size));
    nethernet_stun_message signed_request;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_parse(buffer, size, &signed_request));
    TEST_ASSERT_TRUE(nethernet_stun_message_check_integrity(&signed_request, &server_key));
    TEST_ASSERT_TRUE(nethernet_turn_credentials_verify(&credentials, &signed_request));
    nethernet_turn_credentials_clear(&credentials);
    TEST_ASSERT_FALSE(credentials.keyed);

    char long_name[300];
    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_turn_credentials_init(&credentials, long_name, "x"));
}

static void test_peer_table_channels_wait_before_reuse(void)
{
    nethernet_turn_peer_table table;
    nethernet_turn_peer_table_init(&table, &allocator);
    nethernet_turn_peer *first = nethernet_turn_peer_table_add(&table, &peer_one, 0);
    nethernet_turn_peer *second = nethernet_turn_peer_table_add(&table, &peer_two, 0);
    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_EQUAL_PTR(first, nethernet_turn_peer_table_find(&table, &peer_one));
    TEST_ASSERT_TRUE(nethernet_turn_peer_table_assign_channel(&table, first, 0));
    TEST_ASSERT_TRUE(nethernet_turn_peer_table_assign_channel(&table, second, 0));
    TEST_ASSERT_EQUAL_HEX16(0x4000, first->channel);
    TEST_ASSERT_EQUAL_HEX16(0x4001, second->channel);
    TEST_ASSERT_EQUAL_PTR(second, nethernet_turn_peer_table_find_channel(&table, 0x4001));

    first->installed = true;
    nethernet_turn_peer_table_remove(&table, first, 1000);
    TEST_ASSERT_NULL(nethernet_turn_peer_table_find(&table, &peer_one));
    TEST_ASSERT_NULL(nethernet_turn_peer_table_find_channel(&table, 0x4000));

    /* 0x4000 waits for the binding to lapse plus the reuse delay; every other number is tried first. */
    table.next_channel = 0x4000;
    nethernet_turn_peer *third = nethernet_turn_peer_table_add(&table, &peer_one, 2000);
    TEST_ASSERT_TRUE(nethernet_turn_peer_table_assign_channel(&table, third, 2000));
    TEST_ASSERT_EQUAL_HEX16(0x4002, third->channel);
    nethernet_turn_peer_table_release_channel(&table, third, 2000);
    table.next_channel = 0x4000;
    TEST_ASSERT_TRUE(nethernet_turn_peer_table_assign_channel(&table, third, 1000u + 901000u));
    TEST_ASSERT_EQUAL_HEX16(0x4000, third->channel);
    nethernet_turn_peer_table_release(&table);
}

static void test_allocation_with_challenge(void)
{
    allocate();
    TEST_ASSERT_EQUAL_INT(1, state_changes);
    const nethernet_address *relayed = nethernet_turn_client_relayed(client);
    TEST_ASSERT_NOT_NULL(relayed);
    TEST_ASSERT_EQUAL_UINT16(50000, relayed->port);
    TEST_ASSERT_EQUAL_MEMORY(relayed_address.ip, relayed->ip, 4);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, nethernet_turn_client_start(client, 30));
}

static void test_data_through_channel_and_indications(void)
{
    allocate();
    const size_t before = sent_count;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"ping", 4, 100));
    TEST_ASSERT_EQUAL_size_t(before + 2, sent_count);
    nethernet_stun_message bind = parse_sent(before);
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_CHANNEL_BIND_REQUEST, bind.type);
    assert_signed(&bind, "n1");
    const nethernet_stun_message indication = parse_sent(before + 1);
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_SEND_INDICATION, indication.type);
    nethernet_address peer;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_message_read_xor_address(
                                               &indication, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS, &peer));
    TEST_ASSERT_EQUAL_UINT16(7000, peer.port);

    const reply bound = {
        .type = NETHERNET_TURN_CHANNEL_BIND_SUCCESS,
        .transaction_id = bind.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&bound, 120, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"pong", 4, 130));
    uint16_t channel = 0;
    const uint8_t *payload = NULL;
    size_t payload_size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_channel_data_read(sent[sent_count - 1].data, sent[sent_count - 1].size,
                                                           &channel, &payload, &payload_size));
    TEST_ASSERT_EQUAL_HEX16(0x4000, channel);
    TEST_ASSERT_EQUAL_MEMORY("pong", payload, 4);

    uint8_t incoming[16];
    size_t incoming_size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_channel_data_write(0x4000, "back", 4, incoming, sizeof(incoming),
                                                            &incoming_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_receive(client, incoming, incoming_size, 140));
    TEST_ASSERT_EQUAL_INT(1, data_count);
    TEST_ASSERT_EQUAL_UINT16(7000, data_peer.port);
    TEST_ASSERT_EQUAL_MEMORY("back", data_bytes, 4);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_channel_data_write(0x4005, "lost", 4, incoming, sizeof(incoming),
                                                            &incoming_size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_receive(client, incoming, incoming_size, 141));
    TEST_ASSERT_EQUAL_INT(1, data_count);

    uint8_t buffer[128];
    const uint8_t id[NETHERNET_STUN_TRANSACTION_ID_SIZE] = {9};
    nethernet_stun_writer writer;
    size_t size = 0;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_TURN_DATA_INDICATION, id);
    nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS, &peer_two);
    nethernet_stun_writer_add(&writer, NETHERNET_TURN_ATTRIBUTE_DATA, "data", 4);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_stun_writer_finish(&writer, false, &size));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_receive(client, buffer, size, 150));
    TEST_ASSERT_EQUAL_INT(2, data_count);
    TEST_ASSERT_EQUAL_UINT16(7001, data_peer.port);
    TEST_ASSERT_EQUAL_size_t(1, nethernet_turn_client_peer_count(client));

    const uint8_t large[NETHERNET_TURN_DATAGRAM_LIMIT + 1] = {0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE,
                          nethernet_turn_client_send(client, &peer_one, large, sizeof(large), 160));
}

static void test_refused_channel_falls_back_to_permission(void)
{
    allocate();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"a", 1, 100));
    nethernet_stun_message bind = parse_sent(sent_count - 2);
    const reply refused = {
        .type = NETHERNET_TURN_CHANNEL_BIND_ERROR,
        .transaction_id = bind.transaction_id,
        .error = 400,
        .nonce = NULL,
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&refused, 110, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"b", 1, 120));
    nethernet_stun_message permission = parse_sent(sent_count - 2);
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_CREATE_PERMISSION_REQUEST, permission.type);
    const reply granted = {
        .type = NETHERNET_TURN_CREATE_PERMISSION_SUCCESS,
        .transaction_id = permission.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&granted, 130, NETHERNET_STATUS_OK);
    const size_t before = sent_count;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"c", 1, 140));
    TEST_ASSERT_EQUAL_size_t(before + 1, sent_count);
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_SEND_INDICATION, last_request().type);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_two, (const uint8_t *)"d", 1, 150));
    nethernet_stun_message second_bind = parse_sent(sent_count - 2);
    const reply forbidden = {
        .type = NETHERNET_TURN_CHANNEL_BIND_ERROR,
        .transaction_id = second_bind.transaction_id,
        .error = 403,
        .nonce = NULL,
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&forbidden, 160, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_UNREACHABLE,
                          nethernet_turn_client_send(client, &peer_two, (const uint8_t *)"e", 1, 170));
}

static void test_stale_nonce_and_refresh(void)
{
    allocate();
    TEST_ASSERT_EQUAL_UINT64(15020, nethernet_turn_client_poll(client, 30));
    size_t before = sent_count;
    (void)nethernet_turn_client_poll(client, 540020);
    TEST_ASSERT_TRUE(sent_count > before);
    nethernet_stun_message refresh = last_request();
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_REFRESH_REQUEST, refresh.type);
    uint32_t lifetime = 0;
    TEST_ASSERT_TRUE(nethernet_stun_message_read_u32(&refresh, NETHERNET_TURN_ATTRIBUTE_LIFETIME, &lifetime));
    TEST_ASSERT_EQUAL_UINT32(600, lifetime);

    const reply stale = {
        .type = NETHERNET_TURN_REFRESH_ERROR,
        .transaction_id = refresh.transaction_id,
        .error = 438,
        .nonce = "n2",
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&stale, 540030, NETHERNET_STATUS_OK);
    nethernet_stun_message again = last_request();
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_REFRESH_REQUEST, again.type);
    assert_signed(&again, "n2");

    const reply renewed = {
        .type = NETHERNET_TURN_REFRESH_SUCCESS,
        .transaction_id = again.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 300,
    };
    deliver(&renewed, 540040, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_TURN_CLIENT_READY, nethernet_turn_client_state_of(client));
    const uint64_t next = nethernet_turn_client_poll(client, 540050);
    TEST_ASSERT_TRUE(next <= 540040u + 240000u);

    before = sent_count;
    (void)nethernet_turn_client_poll(client, 540040u + 240000u);
    nethernet_stun_message lost_refresh = last_request();
    TEST_ASSERT_TRUE(sent_count > before);
    const reply mismatch = {
        .type = NETHERNET_TURN_REFRESH_ERROR,
        .transaction_id = lost_refresh.transaction_id,
        .error = 437,
        .nonce = NULL,
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&mismatch, 780100, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_TURN_CLIENT_ALLOCATING, last_state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, last_reason);
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_ALLOCATE_REQUEST, last_request().type);
    TEST_ASSERT_NULL(nethernet_turn_client_relayed(client));
}

static void test_forged_success_is_ignored(void)
{
    allocate();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"a", 1, 100));
    nethernet_stun_message bind = parse_sent(sent_count - 2);
    const reply forged = {
        .type = NETHERNET_TURN_CHANNEL_BIND_SUCCESS,
        .transaction_id = bind.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&forged, 110, NETHERNET_STATUS_IDENTITY_REJECTED);
    const reply genuine = {
        .type = NETHERNET_TURN_CHANNEL_BIND_SUCCESS,
        .transaction_id = bind.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&genuine, 120, NETHERNET_STATUS_OK);

    static const uint8_t garbage[] = {0x01, 0x01, 0x00, 0x08, 1, 2, 3};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_turn_client_receive(client, garbage, sizeof(garbage), 130));
}

static void test_retransmission_then_timeout(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_create(&allocator, "alice", "secret", &callbacks, &client));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_start(client, 0));
    uint64_t now = 0;

    for (size_t index = 0; index < 5; ++index) {
        static const uint64_t expected[] = {500, 1500, 3500, 7500, 15500};
        now = nethernet_turn_client_poll(client, now);
        TEST_ASSERT_EQUAL_UINT64(expected[index], now);
    }

    TEST_ASSERT_EQUAL_size_t(5, sent_count);
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, nethernet_turn_client_poll(client, now));
    TEST_ASSERT_EQUAL_INT(NETHERNET_TURN_CLIENT_FAILED, last_state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_TIMED_OUT, last_reason);
}

/* A stream delivers or fails: requests go out once and channel data is padded to four bytes. */
static void test_stream_mode(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_create(&allocator, "alice", "secret", &callbacks, &client));
    nethernet_turn_client_use_stream(client);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_start(client, 0));
    TEST_ASSERT_EQUAL_UINT64(NETHERNET_TURN_STREAM_TIMEOUT_MS, nethernet_turn_client_poll(client, 0));
    TEST_ASSERT_EQUAL_UINT64(NETHERNET_TURN_STREAM_TIMEOUT_MS, nethernet_turn_client_poll(client, 20000));
    TEST_ASSERT_EQUAL_size_t(1, sent_count);
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, nethernet_turn_client_poll(client, NETHERNET_TURN_STREAM_TIMEOUT_MS));
    TEST_ASSERT_EQUAL_size_t(1, sent_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_TURN_CLIENT_FAILED, last_state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_TIMED_OUT, last_reason);
    nethernet_turn_client_destroy(client);
    client = NULL;
    sent_count = 0;

    allocate();
    nethernet_turn_client_use_stream(client);
    const size_t before = sent_count;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"ping", 4, 100));
    const nethernet_stun_message bind = parse_sent(before);
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_CHANNEL_BIND_REQUEST, bind.type);
    const reply bound = {
        .type = NETHERNET_TURN_CHANNEL_BIND_SUCCESS,
        .transaction_id = bind.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&bound, 120, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"hello", 5, 130));
    const sent_datagram *last = &sent[sent_count - 1];
    TEST_ASSERT_EQUAL_size_t(12, last->size);
    TEST_ASSERT_EQUAL_HEX8(0x40, last->data[0]);
    TEST_ASSERT_EQUAL_UINT8(5, last->data[3]);
    TEST_ASSERT_EQUAL_MEMORY("hello\0\0\0", last->data + 4, 8);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"four", 4, 140));
    TEST_ASSERT_EQUAL_size_t(8, sent[sent_count - 1].size);
}

static void test_allocation_refusals(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_create(&allocator, "alice", "secret", &callbacks, &client));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_start(client, 0));

    for (int round = 0; round < 4; ++round) {
        nethernet_stun_message challenge_request = last_request();
        reply challenge = {
            .type = NETHERNET_TURN_ALLOCATE_ERROR,
            .transaction_id = challenge_request.transaction_id,
            .error = 401,
            .nonce = "n1",
            .sign = false,
            .relayed = false,
            .lifetime = 0,
        };
        deliver(&challenge, 10, NETHERNET_STATUS_OK);
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_TURN_CLIENT_FAILED, last_state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_AUTH_FAILED, last_reason);
    nethernet_turn_client_destroy(client);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_create(&allocator, "alice", "secret", &callbacks, &client));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_start(client, 0));
    nethernet_stun_message quota_request = last_request();
    const reply quota = {
        .type = NETHERNET_TURN_ALLOCATE_ERROR,
        .transaction_id = quota_request.transaction_id,
        .error = 486,
        .nonce = NULL,
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&quota, 10, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED, last_reason);
    nethernet_turn_client_destroy(client);

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_create(&allocator, "alice", "secret", &callbacks, &client));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_turn_client_start(client, 0));
    nethernet_stun_message challenge_request = last_request();
    const reply challenge = {
        .type = NETHERNET_TURN_ALLOCATE_ERROR,
        .transaction_id = challenge_request.transaction_id,
        .error = 401,
        .nonce = "n1",
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&challenge, 10, NETHERNET_STATUS_OK);
    nethernet_stun_message mismatch_request = last_request();
    const reply mismatch = {
        .type = NETHERNET_TURN_ALLOCATE_ERROR,
        .transaction_id = mismatch_request.transaction_id,
        .error = 437,
        .nonce = NULL,
        .sign = false,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&mismatch, 20, NETHERNET_STATUS_OK);
    nethernet_stun_message release = last_request();
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_REFRESH_REQUEST, release.type);
    uint32_t lifetime = 1;
    TEST_ASSERT_TRUE(nethernet_stun_message_read_u32(&release, NETHERNET_TURN_ATTRIBUTE_LIFETIME, &lifetime));
    TEST_ASSERT_EQUAL_UINT32(0, lifetime);
    const reply released = {
        .type = NETHERNET_TURN_REFRESH_SUCCESS,
        .transaction_id = release.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&released, 30, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_ALLOCATE_REQUEST, last_request().type);
}

static void test_idle_peers_are_forgotten_and_active_ones_refreshed(void)
{
    allocate();
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"a", 1, 100));
    nethernet_stun_message first_bind = parse_sent(sent_count - 2);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_turn_client_send(client, &peer_two, (const uint8_t *)"b", 1, 100));
    nethernet_stun_message second_bind = parse_sent(sent_count - 2);
    const reply one = {
        .type = NETHERNET_TURN_CHANNEL_BIND_SUCCESS,
        .transaction_id = first_bind.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 0,
    };
    const reply two = {
        .type = NETHERNET_TURN_CHANNEL_BIND_SUCCESS,
        .transaction_id = second_bind.transaction_id,
        .error = 0,
        .nonce = NULL,
        .sign = true,
        .relayed = false,
        .lifetime = 0,
    };
    deliver(&one, 110, NETHERNET_STATUS_OK);
    deliver(&two, 110, NETHERNET_STATUS_OK);
    TEST_ASSERT_EQUAL_size_t(2, nethernet_turn_client_peer_count(client));

    for (uint64_t now = 5000; now < 540000; now += 5000) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"k", 1, now));
    }

    const size_t before = sent_count;
    (void)nethernet_turn_client_poll(client, 555000);
    TEST_ASSERT_EQUAL_size_t(1, nethernet_turn_client_peer_count(client));
    bool rebound = false;

    for (size_t index = before; index < sent_count; ++index) {
        const nethernet_stun_message message = parse_sent(index);
        rebound = rebound || message.type == NETHERNET_TURN_CHANNEL_BIND_REQUEST;
    }

    TEST_ASSERT_TRUE(rebound);
}

static void test_close_releases_the_allocation(void)
{
    allocate();
    nethernet_turn_client_close(client, 100);
    const nethernet_stun_message release = last_request();
    TEST_ASSERT_EQUAL_HEX16(NETHERNET_TURN_REFRESH_REQUEST, release.type);
    assert_signed(&release, "n1");
    TEST_ASSERT_EQUAL_INT(NETHERNET_TURN_CLIENT_CLOSED, nethernet_turn_client_state_of(client));
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, nethernet_turn_client_poll(client, 200));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"a", 1, 300));
}

static void test_memory_failures(void)
{
    counter.allowed = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OUT_OF_MEMORY,
                          nethernet_turn_client_create(&allocator, "alice", "secret", &callbacks, &client));
    TEST_ASSERT_NULL(client);
    counter.allowed = SIZE_MAX;
    allocate();
    counter.allowed = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED,
                          nethernet_turn_client_send(client, &peer_one, (const uint8_t *)"a", 1, 100));
    counter.allowed = SIZE_MAX;
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_channel_data_framing);
    RUN_TEST(test_long_term_key_signs_requests);
    RUN_TEST(test_peer_table_channels_wait_before_reuse);
    RUN_TEST(test_allocation_with_challenge);
    RUN_TEST(test_data_through_channel_and_indications);
    RUN_TEST(test_refused_channel_falls_back_to_permission);
    RUN_TEST(test_stale_nonce_and_refresh);
    RUN_TEST(test_forged_success_is_ignored);
    RUN_TEST(test_retransmission_then_timeout);
    RUN_TEST(test_stream_mode);
    RUN_TEST(test_allocation_refusals);
    RUN_TEST(test_idle_peers_are_forgotten_and_active_ones_refreshed);
    RUN_TEST(test_close_releases_the_allocation);
    RUN_TEST(test_memory_failures);

    return UNITY_END();
}
