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
 * @file test_websocket.c
 * @brief Tests of WebSocket frames, the handshake and the client against a local server.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "nethernet/runtime.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "web/websocket/websocket_client.h"
#include "web/websocket/websocket_handshake.h"
#include "counting_allocator.h"
#include "test_websocket_server.h"
#include "unity.h"

typedef struct collected {
    int messages;
    int controls;
    nethernet_websocket_opcode last_opcode;
    size_t last_size;
    uint8_t last[200000];
} collected;

static collected seen;

void setUp(void)
{
    memset(&seen, 0, sizeof(seen));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
}

void tearDown(void)
{
    /* Nothing to release: every test frees what it built. */
}

static void collect_message(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                            const size_t size)
{
    (void)context;
    seen.messages++;
    seen.last_opcode = opcode;
    seen.last_size = size;
    memcpy(seen.last, data, size);
}

static void collect_control(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                            const size_t size)
{
    (void)context;
    (void)data;
    (void)size;
    seen.controls++;
    seen.last_opcode = opcode;
}

static const nethernet_websocket_reader_events collect_events = {
    .on_message = collect_message,
    .on_control = collect_control,
};

static void test_frames_round_trip_in_any_split(void)
{
    static counting_allocator counter;
    counting_allocator_reset(&counter);
    const nethernet_allocator allocator = counting_allocator_interface(&counter);
    static uint8_t payload[70000];
    static uint8_t wire[80000];
    const size_t sizes[] = {0, 5, 125, 126, 65535, 65536, 70000};
    const uint8_t mask[4] = {1, 2, 3, 4};

    for (size_t index = 0; index < sizeof(payload); ++index) {
        payload[index] = (uint8_t)(index * 7);
    }

    for (size_t round = 0; round < sizeof(sizes) / sizeof(sizes[0]); ++round) {
        size_t frame_size = 0;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_websocket_frame_write(NETHERNET_WEBSOCKET_BINARY, payload, sizes[round], mask,
                                                              wire, sizeof(wire), &frame_size));
        nethernet_websocket_reader reader;
        nethernet_websocket_reader_init(&reader, &allocator, 100000, true, &collect_events, NULL);
        memset(&seen, 0, sizeof(seen));

        for (size_t offset = 0; offset < frame_size; offset += 1000) {
            const size_t chunk = frame_size - offset < 1000 ? frame_size - offset : 1000;
            TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_websocket_reader_feed(&reader, wire + offset, chunk));
        }

        TEST_ASSERT_EQUAL_INT(1, seen.messages);
        TEST_ASSERT_EQUAL_size_t(sizes[round], seen.last_size);
        TEST_ASSERT_EQUAL_MEMORY(payload, seen.last, sizes[round] > 0 ? sizes[round] : 1);
        nethernet_websocket_reader_release(&reader);
    }

    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
}

static void test_fragments_controls_and_errors(void)
{
    static counting_allocator counter;
    counting_allocator_reset(&counter);
    const nethernet_allocator allocator = counting_allocator_interface(&counter);
    nethernet_websocket_reader reader;
    nethernet_websocket_reader_init(&reader, &allocator, 16, false, &collect_events, NULL);

    static const uint8_t fragmented[] = {0x01, 3, 'a', 'b', 'c', 0x89, 1, 'p', 0x80, 2, 'd', 'e'};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_websocket_reader_feed(&reader, fragmented, sizeof(fragmented)));
    TEST_ASSERT_EQUAL_INT(1, seen.messages);
    TEST_ASSERT_EQUAL_INT(1, seen.controls);
    TEST_ASSERT_EQUAL_size_t(5, seen.last_size);
    TEST_ASSERT_EQUAL_MEMORY("abcde", seen.last, 5);
    TEST_ASSERT_EQUAL_INT(NETHERNET_WEBSOCKET_TEXT, seen.last_opcode);

    static const uint8_t masked[] = {0x81, 0x81, 1, 2, 3, 4, 'x'};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_websocket_reader_feed(&reader, masked, sizeof(masked)));
    nethernet_websocket_reader_release(&reader);

    nethernet_websocket_reader_init(&reader, &allocator, 16, false, &collect_events, NULL);
    static const uint8_t reserved[] = {0xc1, 0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_websocket_reader_feed(&reader, reserved, sizeof(reserved)));
    nethernet_websocket_reader_release(&reader);

    nethernet_websocket_reader_init(&reader, &allocator, 16, false, &collect_events, NULL);
    static const uint8_t large[] = {0x82, 17};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MESSAGE_TOO_LARGE,
                          nethernet_websocket_reader_feed(&reader, large, sizeof(large)));
    nethernet_websocket_reader_release(&reader);

    nethernet_websocket_reader_init(&reader, &allocator, 16, false, &collect_events, NULL);
    static const uint8_t stray[] = {0x80, 1, 'z'};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_websocket_reader_feed(&reader, stray, sizeof(stray)));
    nethernet_websocket_reader_release(&reader);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);

    uint8_t frame[256];
    size_t frame_size = 0;
    const uint8_t big[126] = {0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_websocket_frame_write(NETHERNET_WEBSOCKET_PING, big, sizeof(big), NULL, frame,
                                                          sizeof(frame), &frame_size));
}

static void test_empty_fragments(void)
{
    static counting_allocator counter;
    counting_allocator_reset(&counter);
    const nethernet_allocator allocator = counting_allocator_interface(&counter);
    nethernet_websocket_reader reader;
    nethernet_websocket_reader_init(&reader, &allocator, 16, false, &collect_events, NULL);
    memset(&seen, 0, sizeof(seen));

    static const uint8_t empty[] = {0x02, 0, 0x00, 0, 0x80, 0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_websocket_reader_feed(&reader, empty, sizeof(empty)));
    TEST_ASSERT_EQUAL_INT(1, seen.messages);
    TEST_ASSERT_EQUAL_size_t(0, seen.last_size);
    TEST_ASSERT_EQUAL_INT(NETHERNET_WEBSOCKET_BINARY, seen.last_opcode);

    static const uint8_t trailing[] = {0x01, 0, 0x80, 2, 'o', 'k'};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_websocket_reader_feed(&reader, trailing, sizeof(trailing)));
    TEST_ASSERT_EQUAL_INT(2, seen.messages);
    TEST_ASSERT_EQUAL_MEMORY("ok", seen.last, 2);
    nethernet_websocket_reader_release(&reader);
    TEST_ASSERT_EQUAL_size_t(0, counter.live_bytes);
}

static void test_handshake_check(void)
{
    static const char key[] = "dGhlIHNhbXBsZSBub25jZQ==";
    static const char good[] = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: WebSocket\r\nConnection: Upgrade\r\n"
                               "Sec-WebSocket-Accept:  s3pPLMBiTxaQ9kYGzzhZRbK+xOo= \r\n\r\n";
    int code = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_websocket_handshake_check(good, strlen(good), key, &code));
    TEST_ASSERT_EQUAL_INT(101, code);

    static const char wrong[] = "HTTP/1.1 101 OK\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: AAAA\r\n\r\n";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_SIGNALING_FAILED,
                          nethernet_websocket_handshake_check(wrong, strlen(wrong), key, &code));
    static const char refused[] = "HTTP/1.1 401 Unauthorized\r\n\r\n";
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_SIGNALING_FAILED,
                          nethernet_websocket_handshake_check(refused, strlen(refused), key, &code));
    TEST_ASSERT_EQUAL_INT(401, code);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_websocket_handshake_check("garbage", 7, key, &code));

    char generated[NETHERNET_WEBSOCKET_KEY_SIZE + 1];
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_websocket_handshake_key(generated));
    TEST_ASSERT_EQUAL_size_t(NETHERNET_WEBSOCKET_KEY_SIZE, strlen(generated));
}

typedef struct client_state {
    nethernet_websocket_client *client;
    int opened;
    int messages;
    int closed;
    nethernet_status reason;
    uint16_t code;
    char last[256];
    bool close_on_message;
} client_state;

static void client_open(void *context)
{
    client_state *state = context;
    state->opened++;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_websocket_client_send(state->client, NETHERNET_WEBSOCKET_TEXT, "hello", 5));
}

static void client_message(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                           const size_t size)
{
    client_state *state = context;
    TEST_ASSERT_EQUAL_INT(NETHERNET_WEBSOCKET_TEXT, opcode);
    state->messages++;
    memcpy(state->last, data, size);
    state->last[size] = '\0';

    if (state->close_on_message) {
        nethernet_websocket_client_close(state->client);
        state->client = NULL;
    }
}

static void client_closed(void *context, const nethernet_status reason, const uint16_t code)
{
    client_state *state = context;
    state->closed++;
    state->reason = reason;
    state->code = code;
    state->client = NULL;
}

static const nethernet_websocket_client_events client_events = {
    .on_open = client_open,
    .on_message = client_message,
    .on_closed = client_closed,
};

static void server_echo(void *context, test_websocket_peer *peer, const char *data, const size_t size)
{
    (void)context;
    char reply[300];
    snprintf(reply, sizeof(reply), "echo:%.*s", (int)size, data);
    test_websocket_server_send(peer, reply);
}

static void run_until(nethernet_runtime *runtime, const int *flag)
{
    for (const uint64_t deadline = nethernet_monotonic_clock_now_ms() + 5000;
         *flag == 0 && nethernet_monotonic_clock_now_ms() < deadline;) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 2));
    }

    TEST_ASSERT_NOT_EQUAL(0, *flag);
}

static void test_client_against_a_local_server(void)
{
    nethernet_runtime *runtime = NULL;
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    nethernet_worker *worker = nethernet_runtime_worker_at(runtime, 0);
    const nethernet_allocator *allocator = nethernet_runtime_allocator(runtime);
    test_websocket_server *server = test_websocket_server_open(nethernet_worker_loop(worker), allocator, server_echo,
                                                               NULL);
    TEST_ASSERT_NOT_NULL(server);

    char url[128];
    snprintf(url, sizeof(url), "ws://localhost:%u/ws/v1.0/signaling/42", test_websocket_server_port(server));
    nethernet_websocket_client_setup setup = {
        .url = url,
        .subprotocol = "rta.example.V2",
        .headers = "Authorization: MCToken abc\r\n",
        .tls = NULL,
        .message_limit = 65536,
        .connect_timeout_ms = 5000,
    };
    static client_state state;
    state = (client_state){0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_websocket_client_connect(nethernet_runtime_name_resolver(runtime), worker,
                                                             allocator, &setup, &client_events, &state, &state.client));
    run_until(runtime, &state.messages);
    TEST_ASSERT_EQUAL_INT(1, state.opened);
    TEST_ASSERT_EQUAL_STRING("echo:hello", state.last);
    const char *request = test_websocket_server_last_request(server);
    TEST_ASSERT_NOT_NULL(strstr(request, "GET /ws/v1.0/signaling/42 HTTP/1.1\r\n"));
    TEST_ASSERT_NOT_NULL(strstr(request, "Authorization: MCToken abc\r\n"));
    TEST_ASSERT_NOT_NULL(strstr(request, "Sec-WebSocket-Protocol: rta.example.V2\r\n"));

    test_websocket_server_drop(test_websocket_server_peer(server), 4000);
    run_until(runtime, &state.closed);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CLOSED, state.reason);
    TEST_ASSERT_EQUAL_UINT16(4000, state.code);

    state = (client_state){0};
    state.close_on_message = true;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_websocket_client_connect(nethernet_runtime_name_resolver(runtime), worker,
                                                             allocator, &setup, &client_events, &state, &state.client));
    run_until(runtime, &state.messages);
    TEST_ASSERT_EQUAL_INT(0, state.closed);

    snprintf(url, sizeof(url), "ws://127.0.0.1:1/");
    state = (client_state){0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_websocket_client_connect(nethernet_runtime_name_resolver(runtime), worker,
                                                             allocator, &setup, &client_events, &state, &state.client));
    run_until(runtime, &state.closed);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_CONNECTION_REFUSED, state.reason);
    TEST_ASSERT_EQUAL_INT(0, state.opened);

    setup.url = "wss://localhost/";
    nethernet_websocket_client *refused = NULL;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_websocket_client_connect(nethernet_runtime_name_resolver(runtime), worker,
                                                             allocator, &setup, &client_events, &state, &refused));

    for (int round = 0; round < 20; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 1));
    }

    test_websocket_server_close(server);

    for (int round = 0; round < 10; ++round) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 1));
    }

    nethernet_runtime_destroy(runtime);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_frames_round_trip_in_any_split);
    RUN_TEST(test_fragments_controls_and_errors);
    RUN_TEST(test_empty_fragments);
    RUN_TEST(test_handshake_check);
    RUN_TEST(test_client_against_a_local_server);

    return UNITY_END();
}
