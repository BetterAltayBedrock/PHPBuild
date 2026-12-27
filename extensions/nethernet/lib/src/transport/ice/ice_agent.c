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
 * @file ice_agent.c
 * @brief ICE agent for one component over one UDP socket, without I/O or clocks of its own.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/ice/ice_agent.h"

#include <stdalign.h>
#include <stdbool.h>
#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "security/crypto/hmac_key.h"
#include "security/crypto/random.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"

#define ICE_AGENT_PACING_MS           20u
#define ICE_AGENT_INITIAL_RTO_MS      100u
#define ICE_AGENT_MAXIMUM_RTO_MS      1600u
#define ICE_AGENT_TRANSMISSIONS       7u
#define ICE_AGENT_CONSENT_INTERVAL_MS 4000u
#define ICE_AGENT_CONSENT_JITTER_MS   2000u
#define ICE_AGENT_CONSENT_TIMEOUT_MS  30000u
#define ICE_AGENT_MESSAGE_CAPACITY    256u
#define ICE_AGENT_NO_PAIR             (-1)
#define ICE_AGENT_LEARNED_LIMIT       8u
#define ICE_AGENT_REMOTE_STORAGE      (NETHERNET_ICE_REMOTE_CANDIDATE_LIMIT + ICE_AGENT_LEARNED_LIMIT)

typedef enum ice_pair_state {
    ICE_PAIR_WAITING,
    ICE_PAIR_IN_PROGRESS,
    ICE_PAIR_SUCCEEDED,
    ICE_PAIR_FAILED,
} ice_pair_state;

/* Signaled candidates pair on every enabled path; learned peer-reflexive ones only on the path they came from. */
typedef struct ice_agent_remote {
    nethernet_ice_candidate candidate;
    bool learned;
} ice_agent_remote;

typedef struct ice_agent_pair {
    uint8_t path;
    uint8_t remote;
    ice_pair_state state;
    bool triggered;
    bool nominate;
    bool nomination_sent;
    bool nominated;
    nethernet_ice_role sent_role;
    uint8_t transmissions;
    uint32_t rto_ms;
    uint64_t next_send_ms;
    uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE];
} ice_agent_pair;

/* Consent freshness of the selected pair (RFC 7675). */
typedef struct ice_agent_consent {
    uint64_t last_ms;                                           /* Last answer of the peer. */
    uint64_t next_ms;                                           /* Next request. */
    bool pending;                                               /* A request waits for its answer. */
    uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE]; /* Transaction of that request. */
} ice_agent_consent;

struct nethernet_ice_agent {
    nethernet_allocator allocator;
    nethernet_ice_agent_callbacks callbacks;
    nethernet_ice_role role;
    nethernet_ice_state state;
    uint64_t tie_breaker;
    bool path_enabled[NETHERNET_ICE_PATH_COUNT];
    uint32_t path_priority[NETHERNET_ICE_PATH_COUNT];
    ice_agent_remote remotes[ICE_AGENT_REMOTE_STORAGE];
    uint32_t remote_count;
    uint32_t signaled_count;
    nethernet_ice_credentials local;
    nethernet_ice_credentials remote;
    bool remote_known;
    nethernet_hmac_key local_key;
    nethernet_hmac_key remote_key;
    ice_agent_pair pairs[NETHERNET_ICE_PAIR_LIMIT];
    uint32_t pair_count;
    int selected;
    uint64_t next_check_ms;
    ice_agent_consent consent;
};

nethernet_status nethernet_ice_agent_create(const nethernet_allocator *allocator, const nethernet_ice_role role,
                                            const nethernet_ice_credentials *local, const uint32_t local_priority,
                                            const nethernet_ice_agent_callbacks *callbacks,
                                            nethernet_ice_agent **out_agent)
{
    *out_agent = NULL;
    nethernet_ice_agent *agent = nethernet_allocate_zeroed(allocator, sizeof(*agent), alignof(nethernet_ice_agent));

    if (agent == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    agent->allocator = *allocator;
    agent->callbacks = *callbacks;
    agent->role = role;
    agent->state = NETHERNET_ICE_STATE_CHECKING;
    agent->local = *local;
    agent->path_enabled[NETHERNET_ICE_PATH_DIRECT] = true;
    agent->path_priority[NETHERNET_ICE_PATH_DIRECT] = local_priority;
    agent->selected = ICE_AGENT_NO_PAIR;
    nethernet_status status = nethernet_random_u64(&agent->tie_breaker);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_hmac_key_import_sha1(&agent->local_key, local->password,
                                                NETHERNET_ARRAY_TEXT_LENGTH(local->password));
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, agent, sizeof(*agent));

        return status;
    }

    *out_agent = agent;

    return NETHERNET_STATUS_OK;
}

void nethernet_ice_agent_destroy(nethernet_ice_agent *agent)
{
    if (agent == NULL) {
        return;
    }

    nethernet_hmac_key_destroy(&agent->local_key);
    nethernet_hmac_key_destroy(&agent->remote_key);
    const nethernet_allocator allocator = agent->allocator;
    nethernet_release(&allocator, agent, sizeof(*agent));
}

nethernet_status nethernet_ice_agent_set_remote_credentials(nethernet_ice_agent *agent,
                                                            const nethernet_ice_credentials *remote)
{
    if (agent->remote_known) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    const nethernet_status status = nethernet_hmac_key_import_sha1(&agent->remote_key, remote->password,
                                                                   NETHERNET_ARRAY_TEXT_LENGTH(remote->password));

    if (status == NETHERNET_STATUS_OK) {
        agent->remote = *remote;
        agent->remote_known = true;
    }

    return status;
}

static const nethernet_ice_candidate *ice_agent_pair_candidate(const nethernet_ice_agent *agent,
                                                               const ice_agent_pair *pair)
{
    return &agent->remotes[pair->remote].candidate;
}

static ice_agent_pair *ice_agent_find_pair(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                           const nethernet_address *address)
{
    for (uint32_t index = 0; index < agent->pair_count; index++) {
        ice_agent_pair *pair = &agent->pairs[index];

        if (pair->path == path && nethernet_address_equal(&ice_agent_pair_candidate(agent, pair)->address, address)) {
            return pair;
        }
    }

    return NULL;
}

static uint32_t ice_agent_find_remote(const nethernet_ice_agent *agent, const nethernet_address *address)
{
    for (uint32_t index = 0; index < agent->remote_count; index++) {
        if (nethernet_address_equal(&agent->remotes[index].candidate.address, address)) {
            return index;
        }
    }

    return UINT32_MAX;
}

static ice_agent_pair *ice_agent_add_pair(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                          const uint32_t remote)
{
    if (agent->pair_count == NETHERNET_ICE_PAIR_LIMIT) {
        return NULL;
    }

    ice_agent_pair *pair = &agent->pairs[agent->pair_count++];
    *pair = (ice_agent_pair){.path = (uint8_t)path, .remote = (uint8_t)remote, .state = ICE_PAIR_WAITING};

    return pair;
}

static bool ice_agent_pair_remote(nethernet_ice_agent *agent, const nethernet_ice_path path, const uint32_t remote)
{
    return ice_agent_find_pair(agent, path, &agent->remotes[remote].candidate.address) != NULL ||
           ice_agent_add_pair(agent, path, remote) != NULL;
}

nethernet_status nethernet_ice_agent_add_remote_candidate(nethernet_ice_agent *agent,
                                                          const nethernet_ice_candidate *candidate)
{
    if (candidate == NULL || candidate->address.port == 0 ||
        (candidate->address.family != NETHERNET_ADDRESS_IPV4 && candidate->address.family != NETHERNET_ADDRESS_IPV6)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    uint32_t remote = ice_agent_find_remote(agent, &candidate->address);

    if (remote != UINT32_MAX && !agent->remotes[remote].learned) {
        return NETHERNET_STATUS_OK;
    }

    if (agent->signaled_count == NETHERNET_ICE_REMOTE_CANDIDATE_LIMIT ||
        (remote == UINT32_MAX && agent->remote_count == ICE_AGENT_REMOTE_STORAGE)) {
        return NETHERNET_STATUS_LIMIT_REACHED;
    }

    /* A candidate already learned from a check becomes a signaled one and is checked on every path. */
    if (remote == UINT32_MAX) {
        remote = agent->remote_count++;
    }

    agent->remotes[remote] = (ice_agent_remote){.candidate = *candidate, .learned = false};
    agent->signaled_count++;
    bool fitted = true;

    for (int path = 0; path < NETHERNET_ICE_PATH_COUNT; path++) {
        if (agent->path_enabled[path]) {
            fitted = ice_agent_pair_remote(agent, (nethernet_ice_path)path, remote) && fitted;
        }
    }

    return fitted ? NETHERNET_STATUS_OK : NETHERNET_STATUS_LIMIT_REACHED;
}

nethernet_status nethernet_ice_agent_add_path(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                              const uint32_t local_priority)
{
    if ((int)path < 0 || path >= NETHERNET_ICE_PATH_COUNT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    agent->path_priority[path] = local_priority;

    if (agent->path_enabled[path]) {
        return NETHERNET_STATUS_OK;
    }

    agent->path_enabled[path] = true;
    bool fitted = true;

    for (uint32_t index = 0; index < agent->remote_count; index++) {
        if (!agent->remotes[index].learned) {
            fitted = ice_agent_pair_remote(agent, path, index) && fitted;
        }
    }

    return fitted ? NETHERNET_STATUS_OK : NETHERNET_STATUS_LIMIT_REACHED;
}

static uint64_t ice_agent_pair_priority(const nethernet_ice_agent *agent, const ice_agent_pair *pair)
{
    const uint32_t local_priority = agent->path_priority[pair->path];

    if (agent->role == NETHERNET_ICE_ROLE_CONTROLLING) {
        return nethernet_ice_candidate_pair_priority(local_priority, ice_agent_pair_candidate(agent, pair)->priority);
    }

    return nethernet_ice_candidate_pair_priority(ice_agent_pair_candidate(agent, pair)->priority, local_priority);
}

static void ice_agent_send(nethernet_ice_agent *agent, const nethernet_ice_path path,
                           const nethernet_address *destination, nethernet_stun_writer *writer,
                           const nethernet_hmac_key *key)
{
    size_t size = 0;

    if (nethernet_stun_writer_add_integrity(writer, key) != NETHERNET_STATUS_OK ||
        nethernet_stun_writer_finish(writer, true, &size) != NETHERNET_STATUS_OK) {
        return;
    }

    agent->callbacks.send(agent->callbacks.context, path, destination, writer->bytes.data, size);
}

static void ice_agent_send_request(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                   const nethernet_address *destination,
                                   const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE],
                                   const bool use_candidate)
{
    uint8_t buffer[ICE_AGENT_MESSAGE_CAPACITY];
    char username[(NETHERNET_ICE_UFRAG_LIMIT * 2) + 2];
    const size_t remote_length = NETHERNET_ARRAY_TEXT_LENGTH(agent->remote.ufrag);
    const size_t local_length = NETHERNET_ARRAY_TEXT_LENGTH(agent->local.ufrag);
    memcpy(username, agent->remote.ufrag, remote_length);
    username[remote_length] = ':';
    memcpy(username + remote_length + 1, agent->local.ufrag, local_length);

    nethernet_stun_writer writer;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), NETHERNET_STUN_BINDING_REQUEST, transaction_id);
    nethernet_stun_writer_add(&writer, NETHERNET_STUN_ATTRIBUTE_USERNAME, username, remote_length + 1 + local_length);
    nethernet_stun_writer_add_u32(&writer, NETHERNET_STUN_ATTRIBUTE_PRIORITY,
                                  nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_PEER_REFLEXIVE,
                                                                   (uint16_t)(agent->path_priority[path] >> 8)));
    nethernet_stun_writer_add_u64(&writer,
                                  agent->role == NETHERNET_ICE_ROLE_CONTROLLING
                                      ? NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLING
                                      : NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLED, agent->tie_breaker);

    if (use_candidate) {
        nethernet_stun_writer_add(&writer, NETHERNET_STUN_ATTRIBUTE_USE_CANDIDATE, NULL, 0);
    }

    ice_agent_send(agent, path, destination, &writer, &agent->remote_key);
}

static void ice_agent_send_response(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                    const nethernet_stun_message *request, const nethernet_address *source,
                                    const uint16_t error_code)
{
    uint8_t buffer[ICE_AGENT_MESSAGE_CAPACITY];
    nethernet_stun_writer writer;
    const uint16_t type = error_code == 0 ? NETHERNET_STUN_BINDING_SUCCESS : NETHERNET_STUN_BINDING_ERROR;
    nethernet_stun_writer_begin(&writer, buffer, sizeof(buffer), type, request->transaction_id);

    if (error_code == 0) {
        nethernet_stun_writer_add_xor_address(&writer, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS, source);
    } else {
        nethernet_stun_writer_add_error_code(&writer, error_code, NETHERNET_STUN_REASON_ROLE_CONFLICT);
    }

    ice_agent_send(agent, path, source, &writer, &agent->local_key);
}

static void ice_agent_start_check(nethernet_ice_agent *agent, ice_agent_pair *pair, const uint64_t now_ms)
{
    if (nethernet_random_fill(pair->transaction_id, sizeof(pair->transaction_id)) != NETHERNET_STATUS_OK) {
        return;
    }

    pair->state = ICE_PAIR_IN_PROGRESS;
    pair->triggered = false;
    pair->nomination_sent = pair->nominate && agent->role == NETHERNET_ICE_ROLE_CONTROLLING;
    pair->sent_role = agent->role;
    pair->transmissions = 1;
    pair->rto_ms = ICE_AGENT_INITIAL_RTO_MS;
    pair->next_send_ms = now_ms + pair->rto_ms;
    ice_agent_send_request(agent, (nethernet_ice_path)pair->path, &ice_agent_pair_candidate(agent, pair)->address,
                           pair->transaction_id, pair->nomination_sent);
}

static void ice_agent_change_state(nethernet_ice_agent *agent, const nethernet_ice_state state)
{
    agent->state = state;
    const bool connected = state == NETHERNET_ICE_STATE_CONNECTED;
    const ice_agent_pair *pair = connected ? &agent->pairs[agent->selected] : NULL;
    const nethernet_address *selected = pair != NULL ? &ice_agent_pair_candidate(agent, pair)->address : NULL;
    const nethernet_ice_path path = pair != NULL ? (nethernet_ice_path)pair->path : NETHERNET_ICE_PATH_DIRECT;
    agent->callbacks.on_state(agent->callbacks.context, state, path, selected);
}

static uint64_t ice_agent_consent_delay(const nethernet_ice_agent *agent)
{
    return ICE_AGENT_CONSENT_INTERVAL_MS +
           ((uint64_t)agent->consent.transaction_id[0] * ICE_AGENT_CONSENT_JITTER_MS / 255u);
}

static void ice_agent_select(nethernet_ice_agent *agent, ice_agent_pair *pair, const uint64_t now_ms)
{
    if (agent->state != NETHERNET_ICE_STATE_CHECKING) {
        return;
    }

    agent->selected = (int)(pair - agent->pairs);
    agent->consent.last_ms = now_ms;
    agent->consent.next_ms = now_ms + ice_agent_consent_delay(agent);
    ice_agent_change_state(agent, NETHERNET_ICE_STATE_CONNECTED);
}

static void ice_agent_switch_role(nethernet_ice_agent *agent)
{
    agent->role = agent->role == NETHERNET_ICE_ROLE_CONTROLLING ? NETHERNET_ICE_ROLE_CONTROLLED
                                                                : NETHERNET_ICE_ROLE_CONTROLLING;

    for (uint32_t index = 0; index < agent->pair_count; index++) {
        agent->pairs[index].nominate = false;
        agent->pairs[index].nominated = false;
    }
}

/* RFC 8445, section 7.3.1.1: returns true when the request must be answered with 487. */
static bool ice_agent_resolve_role(nethernet_ice_agent *agent, const nethernet_stun_message *request)
{
    uint64_t peer_tie_breaker = 0;

    if (agent->role == NETHERNET_ICE_ROLE_CONTROLLING &&
        nethernet_stun_message_read_u64(request, NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLING, &peer_tie_breaker)) {
        if (agent->tie_breaker >= peer_tie_breaker) {
            return true;
        }

        ice_agent_switch_role(agent);
    } else if (agent->role == NETHERNET_ICE_ROLE_CONTROLLED &&
               nethernet_stun_message_read_u64(request, NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLED, &peer_tie_breaker)) {
        if (agent->tie_breaker < peer_tie_breaker) {
            return true;
        }

        ice_agent_switch_role(agent);
    }

    return false;
}

static bool ice_agent_username_matches(const nethernet_ice_agent *agent, const nethernet_stun_message *request)
{
    const uint8_t *username = NULL;
    size_t size = 0;
    const size_t local_length = NETHERNET_ARRAY_TEXT_LENGTH(agent->local.ufrag);

    if (!nethernet_stun_message_find(request, NETHERNET_STUN_ATTRIBUTE_USERNAME, &username, &size) ||
        size <= local_length || memcmp(username, agent->local.ufrag, local_length) != 0 ||
        username[local_length] != ':') {
        return false;
    }

    if (!agent->remote_known) {
        return true;
    }

    const size_t remote_length = NETHERNET_ARRAY_TEXT_LENGTH(agent->remote.ufrag);

    return size == local_length + 1 + remote_length &&
           memcmp(username + local_length + 1, agent->remote.ufrag, remote_length) == 0;
}

static nethernet_status ice_agent_handle_request(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                                 const nethernet_stun_message *request, const nethernet_address *source,
                                                 const uint64_t now_ms)
{
    if (!ice_agent_username_matches(agent, request) ||
        !nethernet_stun_message_check_integrity(request, &agent->local_key)) {
        return NETHERNET_STATUS_IDENTITY_REJECTED;
    }

    if (agent->state != NETHERNET_ICE_STATE_FAILED && ice_agent_resolve_role(agent, request)) {
        ice_agent_send_response(agent, path, request, source, NETHERNET_STUN_ERROR_ROLE_CONFLICT);

        return NETHERNET_STATUS_OK;
    }

    ice_agent_send_response(agent, path, request, source, 0);

    if (agent->state != NETHERNET_ICE_STATE_CHECKING) {
        return NETHERNET_STATUS_OK;
    }

    ice_agent_pair *pair = ice_agent_find_pair(agent, path, source);

    if (pair == NULL) {
        uint32_t remote = ice_agent_find_remote(agent, source);

        if (remote == UINT32_MAX) {
            if (agent->remote_count == ICE_AGENT_REMOTE_STORAGE) {
                return NETHERNET_STATUS_LIMIT_REACHED;
            }

            nethernet_ice_candidate learned = {.type = NETHERNET_ICE_CANDIDATE_PEER_REFLEXIVE, .address = *source};

            if (!nethernet_stun_message_read_u32(request, NETHERNET_STUN_ATTRIBUTE_PRIORITY, &learned.priority)) {
                learned.priority = nethernet_ice_candidate_priority(NETHERNET_ICE_CANDIDATE_PEER_REFLEXIVE, 0);
            }

            remote = agent->remote_count++;
            agent->remotes[remote] = (ice_agent_remote){.candidate = learned, .learned = true};
        }

        pair = ice_agent_add_pair(agent, path, remote);

        if (pair == NULL) {
            return NETHERNET_STATUS_LIMIT_REACHED;
        }
    }

    if (pair->state == ICE_PAIR_WAITING || pair->state == ICE_PAIR_FAILED) {
        pair->state = ICE_PAIR_WAITING;
        pair->triggered = true;
    }

    const uint8_t *flag = NULL;
    size_t flag_size = 0;

    if (agent->role == NETHERNET_ICE_ROLE_CONTROLLED &&
        nethernet_stun_message_find(request, NETHERNET_STUN_ATTRIBUTE_USE_CANDIDATE, &flag, &flag_size)) {
        pair->nominated = true;

        if (pair->state == ICE_PAIR_SUCCEEDED) {
            ice_agent_select(agent, pair, now_ms);
        }
    }

    return NETHERNET_STATUS_OK;
}

static bool ice_agent_any_nomination(const nethernet_ice_agent *agent)
{
    for (uint32_t index = 0; index < agent->pair_count; index++) {
        if (agent->pairs[index].nominate) {
            return true;
        }
    }

    return false;
}

static void ice_agent_handle_check_result(nethernet_ice_agent *agent, ice_agent_pair *pair,
                                          const nethernet_stun_message *response, const uint64_t now_ms)
{
    if (response->type == NETHERNET_STUN_BINDING_ERROR) {
        uint16_t code = 0;

        if (nethernet_stun_message_read_error_code(response, &code) && code == NETHERNET_STUN_ERROR_ROLE_CONFLICT) {
            /* The new role is the opposite of the one the check carried, even if the role changed since. */
            if (agent->role == pair->sent_role) {
                ice_agent_switch_role(agent);
            }

            pair->state = ICE_PAIR_WAITING;
            pair->triggered = true;

            return;
        }

        pair->state = ICE_PAIR_FAILED;

        return;
    }

    pair->state = ICE_PAIR_SUCCEEDED;

    if (agent->role == NETHERNET_ICE_ROLE_CONTROLLED) {
        if (pair->nominated) {
            ice_agent_select(agent, pair, now_ms);
        }

        return;
    }

    if (pair->nomination_sent) {
        ice_agent_select(agent, pair, now_ms);

        return;
    }

    /* Regular nomination: the first valid pair is checked again with USE-CANDIDATE. */
    if (!ice_agent_any_nomination(agent)) {
        pair->nominate = true;
        pair->state = ICE_PAIR_WAITING;
        pair->triggered = true;
    }
}

static nethernet_status ice_agent_handle_response(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                                  const nethernet_stun_message *response,
                                                  const nethernet_address *source, const uint64_t now_ms)
{
    if (!agent->remote_known || !nethernet_stun_message_check_integrity(response, &agent->remote_key)) {
        return NETHERNET_STATUS_IDENTITY_REJECTED;
    }

    if (agent->consent.pending &&
        memcmp(response->transaction_id, agent->consent.transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE) == 0) {
        agent->consent.pending = false;

        if (response->type == NETHERNET_STUN_BINDING_SUCCESS) {
            agent->consent.last_ms = now_ms;
        }

        return NETHERNET_STATUS_OK;
    }

    for (uint32_t index = 0; index < agent->pair_count; index++) {
        ice_agent_pair *pair = &agent->pairs[index];

        if (pair->state == ICE_PAIR_IN_PROGRESS && pair->path == path &&
            nethernet_address_equal(&ice_agent_pair_candidate(agent, pair)->address, source) &&
            memcmp(response->transaction_id, pair->transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE) == 0) {
            if (agent->state == NETHERNET_ICE_STATE_CHECKING) {
                ice_agent_handle_check_result(agent, pair, response, now_ms);
            }

            return NETHERNET_STATUS_OK;
        }
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_ice_agent_receive(nethernet_ice_agent *agent, const nethernet_ice_path path,
                                             const nethernet_address *source, const uint8_t *data, const size_t size,
                                             const uint64_t now_ms)
{
    nethernet_stun_message message;

    if (nethernet_stun_message_parse(data, size, &message) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (agent->state == NETHERNET_ICE_STATE_FAILED || (int)path < 0 || path >= NETHERNET_ICE_PATH_COUNT ||
        !agent->path_enabled[path]) {
        return NETHERNET_STATUS_OK;
    }

    switch (message.type) {
    case NETHERNET_STUN_BINDING_REQUEST:
        return ice_agent_handle_request(agent, path, &message, source, now_ms);
    case NETHERNET_STUN_BINDING_SUCCESS:
    case NETHERNET_STUN_BINDING_ERROR:
        return ice_agent_handle_response(agent, path, &message, source, now_ms);
    default:
        return NETHERNET_STATUS_OK;
    }
}

static uint64_t ice_agent_poll_consent(nethernet_ice_agent *agent, const uint64_t now_ms)
{
    const uint64_t expiry = agent->consent.last_ms + ICE_AGENT_CONSENT_TIMEOUT_MS;

    if (now_ms >= expiry) {
        ice_agent_change_state(agent, NETHERNET_ICE_STATE_FAILED);

        return UINT64_MAX;
    }

    if (now_ms >= agent->consent.next_ms &&
        nethernet_random_fill(agent->consent.transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE) ==
        NETHERNET_STATUS_OK) {
        agent->consent.pending = true;
        const ice_agent_pair *selected = &agent->pairs[agent->selected];
        ice_agent_send_request(agent, (nethernet_ice_path)selected->path,
                               &ice_agent_pair_candidate(agent, selected)->address, agent->consent.transaction_id,
                               false);
        agent->consent.next_ms = now_ms + ice_agent_consent_delay(agent);
    }

    return agent->consent.next_ms < expiry ? agent->consent.next_ms : expiry;
}

static void ice_agent_retransmit(nethernet_ice_agent *agent, ice_agent_pair *pair, const uint64_t now_ms)
{
    if (pair->transmissions >= ICE_AGENT_TRANSMISSIONS) {
        pair->state = ICE_PAIR_FAILED;

        return;
    }

    pair->transmissions++;
    pair->rto_ms = pair->rto_ms * 2 > ICE_AGENT_MAXIMUM_RTO_MS ? ICE_AGENT_MAXIMUM_RTO_MS : pair->rto_ms * 2;
    pair->next_send_ms = now_ms + pair->rto_ms;
    ice_agent_send_request(agent, (nethernet_ice_path)pair->path, &ice_agent_pair_candidate(agent, pair)->address,
                           pair->transaction_id, pair->nomination_sent);
}

static ice_agent_pair *ice_agent_next_waiting(nethernet_ice_agent *agent)
{
    ice_agent_pair *best = NULL;

    for (uint32_t index = 0; index < agent->pair_count; index++) {
        ice_agent_pair *pair = &agent->pairs[index];

        if (pair->state != ICE_PAIR_WAITING) {
            continue;
        }

        const bool better = best == NULL || (pair->triggered && !best->triggered) ||
                            (pair->triggered == best->triggered &&
                             ice_agent_pair_priority(agent, pair) > ice_agent_pair_priority(agent, best));

        if (better) {
            best = pair;
        }
    }

    return best;
}

uint64_t nethernet_ice_agent_poll(nethernet_ice_agent *agent, const uint64_t now_ms)
{
    if (agent->state == NETHERNET_ICE_STATE_FAILED) {
        return UINT64_MAX;
    }

    if (agent->state == NETHERNET_ICE_STATE_CONNECTED) {
        return ice_agent_poll_consent(agent, now_ms);
    }

    if (!agent->remote_known) {
        return UINT64_MAX;
    }

    uint64_t next = UINT64_MAX;

    for (uint32_t index = 0; index < agent->pair_count; index++) {
        ice_agent_pair *pair = &agent->pairs[index];

        if (pair->state == ICE_PAIR_IN_PROGRESS && pair->next_send_ms <= now_ms) {
            ice_agent_retransmit(agent, pair, now_ms);
        }

        if (pair->state == ICE_PAIR_IN_PROGRESS && pair->next_send_ms < next) {
            next = pair->next_send_ms;
        }
    }

    if (now_ms >= agent->next_check_ms) {
        ice_agent_pair *pair = ice_agent_next_waiting(agent);

        if (pair != NULL) {
            ice_agent_start_check(agent, pair, now_ms);
            agent->next_check_ms = now_ms + ICE_AGENT_PACING_MS;
        }
    }

    if (ice_agent_next_waiting(agent) != NULL) {
        const uint64_t check_at = agent->next_check_ms > now_ms ? agent->next_check_ms : now_ms;
        next = check_at < next ? check_at : next;
    }

    return next;
}

nethernet_ice_state nethernet_ice_agent_state(const nethernet_ice_agent *agent)
{
    return agent->state;
}

nethernet_ice_role nethernet_ice_agent_role(const nethernet_ice_agent *agent)
{
    return agent->role;
}

const nethernet_address *nethernet_ice_agent_selected(const nethernet_ice_agent *agent)
{
    return agent->selected == ICE_AGENT_NO_PAIR
               ? NULL
               : &ice_agent_pair_candidate(agent, &agent->pairs[agent->selected])->address;
}

nethernet_ice_path nethernet_ice_agent_selected_path(const nethernet_ice_agent *agent)
{
    return agent->selected == ICE_AGENT_NO_PAIR ? NETHERNET_ICE_PATH_DIRECT
                                                : (nethernet_ice_path)agent->pairs[agent->selected].path;
}

void nethernet_ice_agent_remove_path(nethernet_ice_agent *agent, const nethernet_ice_path path)
{
    if ((int)path < 0 || path >= NETHERNET_ICE_PATH_COUNT || !agent->path_enabled[path]) {
        return;
    }

    agent->path_enabled[path] = false;

    for (uint32_t index = 0; index < agent->pair_count; index++) {
        if (agent->pairs[index].path == path) {
            agent->pairs[index].state = ICE_PAIR_FAILED;
        }
    }

    if (agent->state == NETHERNET_ICE_STATE_CONNECTED && agent->pairs[agent->selected].path == path) {
        ice_agent_change_state(agent, NETHERNET_ICE_STATE_FAILED);
    }
}
