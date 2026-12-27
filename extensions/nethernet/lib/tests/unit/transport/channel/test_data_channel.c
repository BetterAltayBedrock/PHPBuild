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
 * @file test_data_channel.c
 * @brief Tests for DCEP and the data channel registry over a pair of SCTP associations.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "security/crypto/crypto_library/crypto_library.h"
#include "transport/channel/data_channel_registry.h"
#include "transport/channel/dcep_message.h"
#include "transport/sctp/sctp_constants.h"
#include "counting_allocator.h"
#include "unity.h"

enum { inbox_capacity = 512, event_capacity = 64 };

typedef struct queued_packet {
    uint64_t due_ms;
    size_t size;
    uint8_t data[NETHERNET_SCTP_PACKET_LIMIT];
} queued_packet;

typedef struct channel_event {
    char kind;
    uint16_t stream;
    bool binary;
    char text[64];
    size_t size;
} channel_event;

typedef struct channel_side {
    int index;
    nethernet_sctp_association *association;
    nethernet_data_channel_registry registry;
    queued_packet inbox[inbox_capacity];
    size_t inbox_count;
    channel_event events[event_capacity];
    size_t event_count;
    bool established;
} channel_side;

static counting_allocator counter;
static nethernet_allocator allocator;
static nethernet_hmac_key cookie_key;
static channel_side sides[2];
static uint64_t now_ms;

/* Sends a message on a channel. An empty one travels as one byte with its own payload protocol, which only peers send:
 * the library sends no empty messages. */
static nethernet_status send_message(const int side, nethernet_data_channel *channel, const bool binary,
                                     const char *text)
{
    nethernet_data_channel_registry *registry = &sides[side].registry;
    const nethernet_sctp_payload_part part = {.data = text, .size = strlen(text)};

    if (part.size == 0) {
        const nethernet_sctp_send_options options = {0};

        return nethernet_sctp_association_send(registry->association, channel->stream,
                                               binary ? NETHERNET_PPID_BINARY_EMPTY : NETHERNET_PPID_STRING_EMPTY, "",
                                               1, &options, now_ms);
    }

    return nethernet_data_channel_registry_send_parts(registry, channel, binary, &part, 1, now_ms);
}

static channel_event *record(channel_side *side, const char kind, const nethernet_data_channel *channel)
{
    TEST_ASSERT_LESS_THAN_size_t(event_capacity, side->event_count);
    channel_event *event = &side->events[side->event_count++];
    memset(event, 0, sizeof(*event));
    event->kind = kind;
    event->stream = channel->stream;

    return event;
}

static void on_open(void *context, nethernet_data_channel *channel)
{
    channel_event *event = record(context, 'o', channel);
    memcpy(event->text, nethernet_data_channel_label(channel), channel->label_size);
}

static void on_message(void *context, nethernet_data_channel *channel, const bool binary, const uint8_t *data,
                       const size_t size)
{
    channel_event *event = record(context, 'm', channel);
    event->binary = binary;
    event->size = size;
    memcpy(event->text, data, size < sizeof(event->text) - 1 ? size : sizeof(event->text) - 1);
}

static void on_closed(void *context, nethernet_data_channel *channel)
{
    record(context, 'c', channel);
}

static void link_send(void *context, const uint8_t *data, const size_t size)
{
    channel_side *other = &sides[1 - ((channel_side *)context)->index];
    TEST_ASSERT_LESS_THAN_size_t(inbox_capacity, other->inbox_count);
    queued_packet *packet = &other->inbox[other->inbox_count++];
    packet->due_ms = now_ms + 5;
    packet->size = size;
    memcpy(packet->data, data, size);
}

static void link_message(void *context, const uint16_t stream, const uint32_t ppid, const uint8_t *data,
                         const size_t size)
{
    channel_side *side = context;
    nethernet_data_channel_registry_receive(&side->registry, stream, ppid, data, size, now_ms);
}

static void link_state(void *context, const nethernet_sctp_state state, const nethernet_status reason)
{
    channel_side *side = context;
    (void)reason;
    side->established = state == NETHERNET_SCTP_STATE_ESTABLISHED;

    if (state == NETHERNET_SCTP_STATE_CLOSED) {
        nethernet_data_channel_registry_close_all(&side->registry);
    }
}

static void link_stream_reset(void *context, const uint16_t stream)
{
    channel_side *side = context;
    nethernet_data_channel_registry_stream_reset(&side->registry, stream, now_ms);
}

static void link_writable(void *context)
{
    (void)context;
}

static void run_for(const uint64_t duration_ms)
{
    for (const uint64_t end = now_ms + duration_ms; now_ms < end;) {
        ++now_ms;

        for (int index = 0; index < 2; ++index) {
            channel_side *side = &sides[index];

            while (side->inbox_count > 0 && side->inbox[0].due_ms <= now_ms) {
                static queued_packet packet;
                packet = side->inbox[0];
                memmove(&side->inbox[0], &side->inbox[1], (side->inbox_count - 1) * sizeof(queued_packet));
                --side->inbox_count;
                nethernet_sctp_association_receive(side->association, packet.data, packet.size, now_ms);
            }

            nethernet_sctp_association_poll(side->association, now_ms);
        }
    }
}

void setUp(void)
{
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_hmac_key_import_sha1(&cookie_key, "channel cookie", 14));
    now_ms = 0;
    static const nethernet_data_channel_callbacks templates = {
        .on_open = on_open,
        .on_message = on_message,
        .on_closed = on_closed,
        .context = NULL,
    };

    for (int index = 0; index < 2; ++index) {
        channel_side *side = &sides[index];
        memset(side, 0, sizeof(*side));
        side->index = index;
        nethernet_sctp_config config = {
            .initiate = index == 0,
            .send_buffer_limit = 256 * 1024,
            .receive_buffer_limit = 256 * 1024,
            .max_message_size = 64 * 1024,
            .max_incoming_size = 64 * 1024,
        };
        nethernet_sctp_association_callbacks callbacks = {
            .send = link_send,
            .on_message = link_message,
            .on_state = link_state,
            .on_stream_reset = link_stream_reset,
            .on_writable = link_writable,
            .context = side,
        };
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sctp_association_create(&allocator, &cookie_key, &config,
                                                                                     &callbacks, &side->association));
        nethernet_data_channel_callbacks channel_callbacks = templates;
        channel_callbacks.context = side;
        nethernet_data_channel_registry_init(&side->registry, &allocator, side->association, index == 0, 4,
                                             &channel_callbacks);
    }

    nethernet_sctp_association_start(sides[0].association, now_ms);
    run_for(100);
    TEST_ASSERT_TRUE(sides[0].established && sides[1].established);
}

void tearDown(void)
{
    for (int index = 0; index < 2; ++index) {
        nethernet_data_channel_registry_release(&sides[index].registry);
        nethernet_sctp_association_destroy(sides[index].association);
    }

    nethernet_hmac_key_destroy(&cookie_key);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
    TEST_ASSERT_FALSE(counter.size_mismatch);
}

static nethernet_data_channel *open_channel(const int side, const char *label, const uint8_t type,
                                            const uint32_t reliability)
{
    const nethernet_data_channel_options options = {
        .label = label,
        .protocol = "",
        .channel_type = type,
        .reliability = reliability,
        .priority = 0,
    };
    nethernet_data_channel *channel = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_data_channel_registry_open(&sides[side].registry, &options, now_ms, &channel));

    return channel;
}

static void test_dcep_open_codec(void)
{
    const nethernet_dcep_open open = {
        .channel_type = NETHERNET_DCEP_PARTIAL_RELIABLE_REXMIT_UNORDERED,
        .priority = 256,
        .reliability = 0,
        .label = (const uint8_t *)"label",
        .label_size = 5,
        .protocol = (const uint8_t *)"proto",
        .protocol_size = 5,
    };
    uint8_t buffer[32];
    const size_t size = nethernet_dcep_open_write(&open, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_size_t(22, size);
    nethernet_dcep_open decoded;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_dcep_open_parse(buffer, size, &decoded));
    TEST_ASSERT_EQUAL_HEX8(0x81, decoded.channel_type);
    TEST_ASSERT_EQUAL_UINT16(256, decoded.priority);
    TEST_ASSERT_EQUAL_MEMORY("label", decoded.label, 5);
    TEST_ASSERT_EQUAL_MEMORY("proto", decoded.protocol, 5);
    TEST_ASSERT_TRUE(nethernet_dcep_channel_type_unordered(decoded.channel_type));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_dcep_open_parse(buffer, size - 1, &decoded));
    buffer[1] = 0x05;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_dcep_open_parse(buffer, size, &decoded));
    TEST_ASSERT_EQUAL_size_t(0, nethernet_dcep_open_write(&open, buffer, 10));
}

static void test_channels_open_with_in_band_negotiation(void)
{
    nethernet_data_channel *reliable = open_channel(0, "ReliableDataChannel", NETHERNET_DCEP_RELIABLE, 0);
    const nethernet_data_channel *unreliable =
        open_channel(0, "UnreliableDataChannel", NETHERNET_DCEP_PARTIAL_RELIABLE_REXMIT_UNORDERED, 0);
    TEST_ASSERT_EQUAL_UINT16(0, reliable->stream);
    TEST_ASSERT_EQUAL_UINT16(2, unreliable->stream);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DATA_CHANNEL_CONNECTING, reliable->state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_message(0, reliable, true, "early"));
    run_for(50);

    TEST_ASSERT_EQUAL_size_t(3, sides[1].event_count);
    TEST_ASSERT_EQUAL_CHAR('o', sides[1].events[0].kind);
    TEST_ASSERT_EQUAL_STRING("ReliableDataChannel", sides[1].events[0].text);
    TEST_ASSERT_EQUAL_CHAR('o', sides[1].events[1].kind);
    TEST_ASSERT_EQUAL_STRING("UnreliableDataChannel", sides[1].events[1].text);
    TEST_ASSERT_EQUAL_CHAR('m', sides[1].events[2].kind);
    TEST_ASSERT_EQUAL_STRING("early", sides[1].events[2].text);
    TEST_ASSERT_EQUAL_size_t(2, sides[0].event_count);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DATA_CHANNEL_OPEN, reliable->state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DATA_CHANNEL_OPEN, unreliable->state);

    nethernet_data_channel *remote = nethernet_data_channel_registry_find(&sides[1].registry, 2);
    TEST_ASSERT_NOT_NULL(remote);
    TEST_ASSERT_TRUE(nethernet_data_channel_label_equals(remote, "UnreliableDataChannel"));
    TEST_ASSERT_FALSE(remote->local);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_message(1, remote, false, "text"));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_message(1, remote, true, ""));
    run_for(50);
    TEST_ASSERT_EQUAL_size_t(4, sides[0].event_count);
    TEST_ASSERT_FALSE(sides[0].events[2].binary);
    TEST_ASSERT_EQUAL_STRING("text", sides[0].events[2].text);
    TEST_ASSERT_TRUE(sides[0].events[3].binary);
    TEST_ASSERT_EQUAL_size_t(0, sides[0].events[3].size);
}

static void test_closing_resets_both_directions(void)
{
    nethernet_data_channel *channel = open_channel(0, "x", NETHERNET_DCEP_RELIABLE, 0);
    run_for(50);
    nethernet_data_channel_registry_close(&sides[0].registry, channel, now_ms);
    TEST_ASSERT_EQUAL_INT(NETHERNET_DATA_CHANNEL_CLOSING, channel->state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_STATE, send_message(0, channel, true, "late"));
    run_for(200);
    TEST_ASSERT_EQUAL_CHAR('c', sides[1].events[sides[1].event_count - 1].kind);
    TEST_ASSERT_EQUAL_CHAR('c', sides[0].events[sides[0].event_count - 1].kind);
    TEST_ASSERT_EQUAL_size_t(0, sides[0].registry.count);
    TEST_ASSERT_EQUAL_size_t(0, sides[1].registry.count);

    nethernet_data_channel *again = open_channel(0, "y", NETHERNET_DCEP_RELIABLE, 0);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, send_message(0, again, true, "fresh"));
    run_for(50);
    TEST_ASSERT_EQUAL_STRING("fresh", sides[1].events[sides[1].event_count - 1].text);
}

static void test_limits_unknown_payloads_and_association_loss(void)
{
    for (int index = 0; index < 4; ++index) {
        open_channel(1, "server", NETHERNET_DCEP_RELIABLE, 0);
    }

    const nethernet_data_channel_options options = {
        .label = "extra",
        .protocol = NULL,
        .channel_type = NETHERNET_DCEP_RELIABLE,
        .reliability = 0,
        .priority = 0,
    };
    nethernet_data_channel *channel = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED,
                          nethernet_data_channel_registry_open(&sides[1].registry, &options, now_ms, &channel));
    TEST_ASSERT_EQUAL_UINT16(7, sides[1].registry.channels->stream);
    run_for(50);
    TEST_ASSERT_EQUAL_size_t(4, sides[0].registry.count);

    const nethernet_sctp_send_options reliable = {.unordered = false, .max_retransmissions = UINT16_MAX,
                                                  .lifetime_ms = 0};
    static const uint32_t ignored[] = {52, 54, 99}; /* The deprecated partial binary and text, and an unknown one. */
    size_t before = sides[0].event_count;
    const size_t held_before = counter.live_bytes;

    for (size_t index = 0; index < sizeof(ignored) / sizeof(ignored[0]); ++index) {
        nethernet_sctp_association_send(sides[1].association, 1, ignored[index], "ab", 2, &reliable, now_ms);
    }

    run_for(200);
    TEST_ASSERT_EQUAL_size_t(before, sides[0].event_count);
    TEST_ASSERT_EQUAL_size_t(held_before, counter.live_bytes);
    nethernet_sctp_association_send(sides[1].association, 1, NETHERNET_PPID_BINARY, "ef", 2, &reliable, now_ms);
    run_for(200);
    TEST_ASSERT_EQUAL_size_t(before + 1, sides[0].event_count);
    TEST_ASSERT_EQUAL_STRING("ef", sides[0].events[before].text);

    before = sides[0].event_count;
    nethernet_sctp_association_abort(sides[1].association);
    run_for(50);
    TEST_ASSERT_EQUAL_size_t(before + 4, sides[0].event_count);
    TEST_ASSERT_EQUAL_size_t(0, sides[0].registry.count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_dcep_open_codec);
    RUN_TEST(test_channels_open_with_in_band_negotiation);
    RUN_TEST(test_closing_resets_both_directions);
    RUN_TEST(test_limits_unknown_payloads_and_association_loss);

    return UNITY_END();
}
