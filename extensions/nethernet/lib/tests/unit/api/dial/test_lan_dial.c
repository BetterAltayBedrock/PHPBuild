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
 * @file test_lan_dial.c
 * @brief LAN scans and dials against a host made by the test, which may answer what no library host would.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "nethernet/dial.h"
#include "nethernet/lan.h"
#include "nethernet/runtime.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/net/udp_socket/udp_socket.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/crypto_library/crypto_library.h"
#include "signaling/lan/lan_cipher.h"
#include "signaling/lan/lan_packet.h"
#include "signaling/lan/lan_server_data.h"
#include "signaling/lan/lan_signaling.h"
#include "transport/sdp/sdp_description.h"
#include "unity.h"

enum { host_network_id = 77, crowd_size = 300, games_reported = 256 };

static const nethernet_address loopback = {.family = NETHERNET_ADDRESS_IPV4, .port = 0, .scope_id = 0,
                                           .ip = {127, 0, 0, 1}};

/* Host that answers every offer with a description without identity. */
typedef struct nameless_host {
    nethernet_lan_signaling *signaling;
    int offers;
} nameless_host;

typedef struct dial_outcome {
    bool closed;
    nethernet_close_reason reason;
    int trust_calls;
} dial_outcome;

/* One socket that answers a discovery request as many different games. */
typedef struct crowd {
    nethernet_lan_cipher cipher;
    nethernet_udp_socket *socket;
    int requests;
    int reported;
    bool done;
} crowd;

static nethernet_runtime *runtime;

static void poll_for(const uint64_t duration_ms, const bool *until)
{
    const uint64_t deadline = nethernet_monotonic_clock_now_ms() + duration_ms;

    while (!*until && nethernet_monotonic_clock_now_ms() < deadline) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_poll(runtime, 5));
    }
}

void setUp(void)
{
    nethernet_runtime_config config;
    nethernet_runtime_config_init(&config);
    config.worker_count = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_runtime_create(&config, &runtime));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
}

void tearDown(void)
{
    nethernet_runtime_destroy(runtime);
}

static void nameless_on_signal(void *context, const uint64_t sender_id, const nethernet_address *source,
                               const nethernet_negotiation_signal *signal)
{
    nameless_host *host = context;

    if (signal->kind != NETHERNET_NEGOTIATION_CONNECT_REQUEST) {
        return;
    }

    host->offers++;
    static const uint8_t fingerprint[NETHERNET_SHA256_SIZE] = {1};
    static const nethernet_ice_credentials credentials = {.ufrag = "hostfrag", .password = "hostpasswordhostpassword"};
    const nethernet_sdp_local_description local = {
        .session_id = 1,
        .credentials = &credentials,
        .fingerprint = fingerprint,
        .setup = NETHERNET_SDP_SETUP_ACTIVE,
        .mid = NETHERNET_SDP_MID_DATA,
        .max_message_size = 262144,
        .identity = NULL,
        .trickle = true,
    };
    char answer[1024];
    size_t size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_sdp_description_write(&local, answer, sizeof(answer), &size));
    const nethernet_negotiation_signal reply = {
        .kind = NETHERNET_NEGOTIATION_CONNECT_RESPONSE,
        .connection_id = signal->connection_id,
        .data = answer,
        .data_size = size,
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_signaling_send(host->signaling, sender_id, source, &reply));
}

static void on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    dial_outcome *outcome = user;
    (void)session;
    outcome->closed = true;
    outcome->reason = reason;
}

static bool trust_any_key(const uint8_t thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE], const char *domain, void *user)
{
    dial_outcome *outcome = user;
    (void)thumbprint;
    (void)domain;
    outcome->trust_calls++;

    return true;
}

static dial_outcome dial_nameless_host(const nethernet_host_trust_function trust_host)
{
    const nethernet_lan_signaling_events events = {.on_signal = nameless_on_signal, .on_response = NULL};
    nameless_host host = {.signaling = NULL, .offers = 0};
    static dial_outcome outcome;
    outcome = (dial_outcome){.closed = false, .reason = NETHERNET_CLOSE_LOCAL, .trust_calls = 0};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_lan_signaling_open(nethernet_runtime_worker_at(runtime, 0),
                                                       nethernet_runtime_allocator(runtime), &loopback, host_network_id,
                                                       &events, &host, &host.signaling));
    nethernet_lan_dial_config config;
    nethernet_lan_dial_config_init(&config);
    config.server_address = nethernet_lan_signaling_local_address(host.signaling);
    config.server_network_id = host_network_id;
    config.signaling_address = loopback;
    config.local_address = loopback;
    config.trust_host = trust_host;
    config.trust_user = &outcome;
    config.events.on_closed = on_closed;
    config.events.user = &outcome;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_dial(runtime, &config));
    poll_for(1000, &outcome.closed);
    TEST_ASSERT_EQUAL_INT(1, host.offers);
    nethernet_lan_signaling_close(host.signaling);

    return outcome;
}

static void test_a_pinned_host_must_show_its_identity(void)
{
    const dial_outcome outcome = dial_nameless_host(trust_any_key);
    TEST_ASSERT_TRUE(outcome.closed);
    TEST_ASSERT_EQUAL_INT(NETHERNET_CLOSE_IDENTITY_REJECTED, outcome.reason);
    TEST_ASSERT_EQUAL_INT(0, outcome.trust_calls);
}

/* The game sends no identity on the LAN; without a decision to take, its answer is accepted. */
static void test_a_host_without_identity_is_accepted_without_pin(void)
{
    const dial_outcome outcome = dial_nameless_host(NULL);
    TEST_ASSERT_FALSE(outcome.closed);
}

static void crowd_on_datagram(void *context, const nethernet_address *source, const uint8_t *data, const size_t size)
{
    crowd *games = context;
    (void)data;
    (void)size;
    games->requests++;
    static nethernet_lan_server_data game;
    game = (nethernet_lan_server_data){.name = "Game", .version = "1.26.60", .level = "Level",
                                       .connection_type = NETHERNET_LAN_CONNECTION_TYPE};
    uint8_t server_data[NETHERNET_LAN_SERVER_DATA_LIMIT];
    size_t server_data_size = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_server_data_write(&game, server_data, sizeof(server_data),
                                                                               &server_data_size));

    for (uint64_t game_id = 1; game_id <= crowd_size; game_id++) {
        const nethernet_lan_packet packet = {
            .kind = NETHERNET_LAN_PACKET_RESPONSE,
            .sender_id = game_id,
            .recipient_id = 0,
            .data = server_data,
            .data_size = server_data_size,
        };
        uint8_t payload[2048];
        uint8_t sealed[2200];
        size_t payload_size = 0;
        size_t sealed_size = 0;
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                              nethernet_lan_packet_write(&packet, payload, sizeof(payload), &payload_size));
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_cipher_seal(&games->cipher, payload, payload_size,
                                                                             sealed, sizeof(sealed), &sealed_size));
        (void)nethernet_udp_socket_send(games->socket, source, sealed, sealed_size);
    }
}

static void on_server(const nethernet_lan_server *server, void *user)
{
    crowd *games = user;
    (void)server;
    games->reported++;
}

static void on_scan_done(const nethernet_status status, void *user)
{
    crowd *games = user;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, status);
    games->done = true;
}

static void test_a_scan_reports_each_game_once_whatever_their_number(void)
{
    static crowd games;
    memset(&games, 0, sizeof(games));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_cipher_init(&games.cipher));
    nethernet_udp_socket_options options;
    nethernet_udp_socket_options_init(&options);
    nethernet_event_loop *loop = nethernet_worker_loop(nethernet_runtime_worker_at(runtime, 0));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_udp_socket_open(loop, &loopback, &options, crowd_on_datagram,
                                                                         &games, &games.socket));
    nethernet_lan_scan_config config;
    nethernet_lan_scan_config_init(&config);
    config.local_address = loopback;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_udp_socket_local_address(games.socket, &config.broadcast_address));
    config.duration_ms = 1500;
    config.interval_ms = 200;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_lan_scan(runtime, &config, on_server, on_scan_done, &games));
    poll_for(10000, &games.done);
    TEST_ASSERT_TRUE(games.done);
    TEST_ASSERT_GREATER_THAN_INT(1, games.requests);
    TEST_ASSERT_EQUAL_INT(games_reported, games.reported);
    nethernet_udp_socket_close(games.socket);
    nethernet_lan_cipher_destroy(&games.cipher);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_pinned_host_must_show_its_identity);
    RUN_TEST(test_a_host_without_identity_is_accepted_without_pin);
    RUN_TEST(test_a_scan_reports_each_game_once_whatever_their_number);

    return UNITY_END();
}
