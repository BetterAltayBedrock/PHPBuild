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
 * @file test_ice_agent.c
 * @brief Tests for the ICE agent: two agents connected through a simulated network with a manual clock.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <string.h>

#include "security/crypto/crypto_library/crypto_library.h"
#include "transport/ice/ice_agent.h"
#include "counting_allocator.h"
#include "unity.h"

enum { queue_limit = 256 };

typedef struct datagram {
    nethernet_ice_path path;
    nethernet_address source;
    nethernet_address destination;
    uint8_t data[512];
    size_t size;
} datagram;

typedef struct simulated_network {
    datagram queue[queue_limit];
    int count;
    bool drop_all;
    nethernet_address blackhole;
} simulated_network;

typedef struct peer {
    nethernet_ice_agent *agent;
    nethernet_address address;
    nethernet_address relayed;
    bool has_relay;
    bool blocks_direct;
    int direct_sends;
    nethernet_ice_path selected_path;
    simulated_network *network;
    nethernet_ice_state state;
    nethernet_address selected;
    int state_changes;
} peer;

static counting_allocator counter;
static nethernet_allocator allocator;
static simulated_network network;
static uint64_t now;

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_crypto_library_acquire());
    counting_allocator_reset(&counter);
    allocator = counting_allocator_interface(&counter);
    memset(&network, 0, sizeof(network));
    now = 1000;
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_size_t(0, counter.live_blocks);
}

/* Through the relay a datagram leaves from the relayed address, as a TURN server forwards it. */
static void peer_send(void *context, const nethernet_ice_path path, const nethernet_address *destination,
                      const uint8_t *data, const size_t size)
{
    peer *self = context;
    self->direct_sends += path == NETHERNET_ICE_PATH_DIRECT ? 1 : 0;

    if (self->network->drop_all || nethernet_address_equal(destination, &self->network->blackhole) ||
        self->network->count == queue_limit) {
        return;
    }

    datagram *item = &self->network->queue[self->network->count++];
    item->path = path;
    item->source = path == NETHERNET_ICE_PATH_RELAY ? self->relayed : self->address;
    item->destination = *destination;
    memcpy(item->data, data, size);
    item->size = size;
}

static void peer_on_state(void *context, const nethernet_ice_state state, const nethernet_ice_path path,
                          const nethernet_address *selected)
{
    peer *self = context;
    self->state = state;
    self->state_changes++;
    self->selected_path = path;

    if (selected != NULL) {
        self->selected = *selected;
    }
}

static void peer_create(peer *self, const char *address, const nethernet_ice_role role,
                        nethernet_ice_credentials *credentials)
{
    memset(self, 0, sizeof(*self));
    self->network = &network;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse(address, &self->address));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_credentials_generate(credentials));
    const nethernet_ice_agent_callbacks callbacks = {.send = peer_send, .on_state = peer_on_state, .context = self};
    const uint32_t priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_HOST, 65535);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_agent_create(&allocator, role, credentials, priority, &callbacks,
                                                     &self->agent));
}

static void add_candidate(peer *self, const peer *remote)
{
    const nethernet_ice_candidate candidate = {
        .type = NETHERNET_ICE_CANDIDATE_HOST,
        .address = remote->address,
        .priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_HOST, 65535),
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_add_remote_candidate(self->agent, &candidate));
}

/* Delivers queued datagrams and polls both agents in 5 ms steps. */
static void run_for(peer *first, peer *second, const uint64_t duration_ms)
{
    const uint64_t end = now + duration_ms;

    while (now < end) {
        while (network.count > 0) {
            datagram item = network.queue[0];
            memmove(network.queue, network.queue + 1, sizeof(datagram) * (size_t)(network.count - 1));
            network.count--;
            nethernet_ice_path path = NETHERNET_ICE_PATH_DIRECT;
            const peer *target = NULL;

            for (int index = 0; index < 2 && target == NULL; index++) {
                const peer *candidate = index == 0 ? first : second;

                if (nethernet_address_equal(&item.destination, &candidate->address) && !candidate->blocks_direct) {
                    target = candidate;
                } else if (candidate->has_relay && nethernet_address_equal(&item.destination, &candidate->relayed)) {
                    target = candidate;
                    path = NETHERNET_ICE_PATH_RELAY;
                }
            }

            if (target != NULL) {
                nethernet_ice_agent_receive(target->agent, path, &item.source, item.data, item.size, now);
            }
        }

        nethernet_ice_agent_poll(first->agent, now);
        nethernet_ice_agent_poll(second->agent, now);
        now += 5;
    }
}

static void give_relay(peer *self, const char *relayed)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse(relayed, &self->relayed));
    self->has_relay = true;
    const uint32_t priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_RELAYED, 65535);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_agent_add_path(self->agent, NETHERNET_ICE_PATH_RELAY, priority));
}

static void add_relayed_candidate(peer *self, const peer *remote)
{
    const nethernet_ice_candidate candidate = {
        .type = NETHERNET_ICE_CANDIDATE_RELAYED,
        .address = remote->relayed,
        .priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_RELAYED, 65535),
    };
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_add_remote_candidate(self->agent, &candidate));
}

static void connect_pair(peer *offerer, peer *answerer, nethernet_ice_credentials *offer,
                         nethernet_ice_credentials *answer)
{
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_set_remote_credentials(offerer->agent, answer));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_set_remote_credentials(answerer->agent, offer));
}

static void test_two_agents_connect(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.0.2.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    connect_pair(&client, &server, &client_credentials, &server_credentials);
    add_candidate(&client, &server);
    add_candidate(&server, &client);

    run_for(&client, &server, 500);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, server.state);
    TEST_ASSERT_TRUE(nethernet_address_equal(&server.address, &client.selected));
    TEST_ASSERT_TRUE(nethernet_address_equal(&client.address, &server.selected));
    TEST_ASSERT_EQUAL_INT(1, client.state_changes);
    TEST_ASSERT_TRUE(nethernet_address_equal(&client.address, nethernet_ice_agent_selected(server.agent)));

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

static void test_controlled_side_learns_a_peer_reflexive_candidate(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    peer_create(&client, "198.51.100.4:61000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.0.2.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    connect_pair(&client, &server, &client_credentials, &server_credentials);
    add_candidate(&client, &server);

    run_for(&client, &server, 500);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, server.state);
    TEST_ASSERT_TRUE(nethernet_address_equal(&client.address, &server.selected));

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

static void test_wrong_password_never_connects(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    nethernet_ice_credentials forged;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.0.2.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_credentials_generate(&forged));
    memcpy(forged.ufrag, server_credentials.ufrag, sizeof(forged.ufrag));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_set_remote_credentials(client.agent, &forged));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK,
                          nethernet_ice_agent_set_remote_credentials(server.agent, &client_credentials));
    add_candidate(&client, &server);
    add_candidate(&server, &client);

    run_for(&client, &server, 3000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CHECKING, nethernet_ice_agent_state(client.agent));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CHECKING, nethernet_ice_agent_state(server.agent));

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

static void test_role_conflict_is_resolved(void)
{
    peer first;
    peer second;
    nethernet_ice_credentials first_credentials;
    nethernet_ice_credentials second_credentials;
    peer_create(&first, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &first_credentials);
    peer_create(&second, "10.0.0.3:50000", NETHERNET_ICE_ROLE_CONTROLLING, &second_credentials);
    connect_pair(&first, &second, &first_credentials, &second_credentials);
    add_candidate(&first, &second);
    add_candidate(&second, &first);

    run_for(&first, &second, 2000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, first.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, second.state);
    TEST_ASSERT_NOT_EQUAL_INT(nethernet_ice_agent_role(first.agent), nethernet_ice_agent_role(second.agent));

    nethernet_ice_agent_destroy(first.agent);
    nethernet_ice_agent_destroy(second.agent);
}

static void test_consent_expires_when_the_peer_goes_silent(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.0.2.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    connect_pair(&client, &server, &client_credentials, &server_credentials);
    add_candidate(&client, &server);
    add_candidate(&server, &client);
    run_for(&client, &server, 500);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, client.state);

    run_for(&client, &server, 20000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, client.state);

    network.drop_all = true;
    run_for(&client, &server, 31000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_FAILED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_FAILED, server.state);
    TEST_ASSERT_EQUAL_UINT64(UINT64_MAX, nethernet_ice_agent_poll(client.agent, now));

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

static void test_unreachable_candidate_fails_and_a_later_one_connects(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.0.2.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    connect_pair(&client, &server, &client_credentials, &server_credentials);

    nethernet_ice_candidate dead = {.type = NETHERNET_ICE_CANDIDATE_HOST};
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("203.0.113.9:7000", &dead.address));
    dead.priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_HOST, 65535);
    network.blackhole = dead.address;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_add_remote_candidate(client.agent, &dead));

    run_for(&client, &server, 10000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CHECKING, nethernet_ice_agent_state(client.agent));

    add_candidate(&client, &server);
    run_for(&client, &server, 500);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, client.state);

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

static void test_candidate_limit_and_validation(void)
{
    peer client;
    nethernet_ice_credentials credentials;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &credentials);
    nethernet_ice_candidate candidate = {.type = NETHERNET_ICE_CANDIDATE_HOST, .priority = 1};

    for (unsigned index = 0; index < NETHERNET_ICE_REMOTE_CANDIDATE_LIMIT; index++) {
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_address_parse("198.51.100.1:1000", &candidate.address));
        candidate.address.port = (uint16_t)(1000 + index);
        TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_add_remote_candidate(client.agent, &candidate));
    }

    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_agent_add_remote_candidate(client.agent, &candidate));
    candidate.address.port = 9;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_LIMIT_REACHED,
                          nethernet_ice_agent_add_remote_candidate(client.agent, &candidate));
    candidate.address.port = 0;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_ice_agent_add_remote_candidate(client.agent, &candidate));

    nethernet_ice_agent_destroy(client.agent);
}

static void test_credentials_syntax(void)
{
    nethernet_ice_credentials credentials;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_credentials_generate(&credentials));
    TEST_ASSERT_EQUAL_size_t(8, strlen(credentials.ufrag));
    TEST_ASSERT_EQUAL_size_t(24, strlen(credentials.password));

    nethernet_ice_credentials copy;
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_OK, nethernet_ice_credentials_set("abcd", "0123456789abcdefghij+/", &copy));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_ice_credentials_set("abc", "0123456789abcdefghij+/", &copy));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED, nethernet_ice_credentials_set("abcd", "short", &copy));
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_MALFORMED,
                          nethernet_ice_credentials_set("ab:d", "0123456789abcdefghij+/", &copy));
}

static void test_relayed_candidate_reaches_a_blocked_host(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.168.1.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    server.blocks_direct = true;
    give_relay(&server, "198.51.100.10:50000");
    connect_pair(&client, &server, &client_credentials, &server_credentials);
    add_candidate(&client, &server);
    add_relayed_candidate(&client, &server);
    add_candidate(&server, &client);

    run_for(&client, &server, 2000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, server.state);
    TEST_ASSERT_TRUE(nethernet_address_equal(&server.relayed, &client.selected));
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_PATH_DIRECT, client.selected_path);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_PATH_RELAY, server.selected_path);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_PATH_RELAY, nethernet_ice_agent_selected_path(server.agent));
    TEST_ASSERT_TRUE(nethernet_address_equal(&client.address, &server.selected));

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

static void test_relay_only_sends_nothing_directly(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.0.2.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    nethernet_ice_agent_remove_path(server.agent, NETHERNET_ICE_PATH_DIRECT);
    give_relay(&server, "198.51.100.10:50000");
    connect_pair(&client, &server, &client_credentials, &server_credentials);
    add_relayed_candidate(&client, &server);
    add_candidate(&server, &client);

    /* A check that reaches the host address directly is not answered. */
    add_candidate(&client, &server);
    run_for(&client, &server, 2000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, server.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_PATH_RELAY, server.selected_path);
    TEST_ASSERT_EQUAL_INT(0, server.direct_sends);

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

static void test_relay_path_added_after_the_candidates(void)
{
    peer client;
    peer server;
    nethernet_ice_credentials client_credentials;
    nethernet_ice_credentials server_credentials;
    peer_create(&client, "10.0.0.2:50000", NETHERNET_ICE_ROLE_CONTROLLING, &client_credentials);
    peer_create(&server, "192.0.2.10:19132", NETHERNET_ICE_ROLE_CONTROLLED, &server_credentials);
    client.blocks_direct = true;
    connect_pair(&client, &server, &client_credentials, &server_credentials);
    add_candidate(&client, &server);
    add_candidate(&server, &client);
    run_for(&client, &server, 300);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CHECKING, client.state);

    /* Checks through the relay leave from the relayed address, which the host learns as peer-reflexive. */
    give_relay(&client, "198.51.100.20:60000");
    run_for(&client, &server, 3000);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_CONNECTED, server.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_PATH_RELAY, client.selected_path);
    TEST_ASSERT_TRUE(nethernet_address_equal(&client.relayed, &server.selected));

    nethernet_ice_agent_remove_path(client.agent, NETHERNET_ICE_PATH_RELAY);
    TEST_ASSERT_EQUAL_INT(NETHERNET_ICE_STATE_FAILED, client.state);
    TEST_ASSERT_EQUAL_INT(NETHERNET_STATUS_INVALID_ARGUMENT,
                          nethernet_ice_agent_add_path(client.agent, NETHERNET_ICE_PATH_COUNT, 1));

    nethernet_ice_agent_destroy(client.agent);
    nethernet_ice_agent_destroy(server.agent);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_relayed_candidate_reaches_a_blocked_host);
    RUN_TEST(test_relay_only_sends_nothing_directly);
    RUN_TEST(test_relay_path_added_after_the_candidates);
    RUN_TEST(test_two_agents_connect);
    RUN_TEST(test_controlled_side_learns_a_peer_reflexive_candidate);
    RUN_TEST(test_wrong_password_never_connects);
    RUN_TEST(test_role_conflict_is_resolved);
    RUN_TEST(test_consent_expires_when_the_peer_goes_silent);
    RUN_TEST(test_unreachable_candidate_fails_and_a_later_one_connects);
    RUN_TEST(test_candidate_limit_and_validation);
    RUN_TEST(test_credentials_syntax);

    return UNITY_END();
}
