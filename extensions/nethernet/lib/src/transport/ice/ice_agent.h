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
 * @file ice_agent.h
 * @brief ICE agent for one component over one UDP socket, without I/O or clocks of its own.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_ICE_AGENT_H
#define NETHERNET_TRANSPORT_ICE_ICE_AGENT_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "transport/ice/ice_candidate.h"
#include "transport/ice/ice_credentials.h"
#include "transport/ice/ice_path.h"

/**
 * @brief Connectivity checks, nomination and consent freshness (RFC 8445, RFC 7675).
 *
 * The owner passes received STUN messages to nethernet_ice_agent_receive(), calls nethernet_ice_agent_poll()
 * at the time it returns, and transmits what the agent hands to the send callback. Local candidates
 * share one socket and reach remote candidates either directly or through a TURN relay, so a pair is a path
 * and a remote candidate. Not synchronized.
 */
typedef struct nethernet_ice_agent nethernet_ice_agent;

/** @brief Most remote candidates kept per agent; further candidates are refused. */
#define NETHERNET_ICE_REMOTE_CANDIDATE_LIMIT 16u

/** @brief Most candidate pairs, peer-reflexive ones included. */
#define NETHERNET_ICE_PAIR_LIMIT (NETHERNET_ICE_REMOTE_CANDIDATE_LIMIT * NETHERNET_ICE_PATH_COUNT)

/** @brief Role in the nomination procedure. */
typedef enum nethernet_ice_role {
    NETHERNET_ICE_ROLE_CONTROLLED = 0, /**< Follows the peer's nomination; the answering side. */
    NETHERNET_ICE_ROLE_CONTROLLING,    /**< Nominates the pair; the offering side. */
} nethernet_ice_role;

/** @brief Connection state. */
typedef enum nethernet_ice_state {
    NETHERNET_ICE_STATE_CHECKING = 0, /**< Looking for a working pair. */
    NETHERNET_ICE_STATE_CONNECTED,    /**< A pair is selected and consent is fresh. */
    NETHERNET_ICE_STATE_FAILED,       /**< Consent expired; the agent does nothing more. */
} nethernet_ice_state;

/** @brief Callbacks of an agent. They must not destroy the agent. */
typedef struct nethernet_ice_agent_callbacks {
    /**
     * @brief Transmits a STUN message.
     *
     * @param context     Value of this structure.
     * @param path        Path of the pair.
     * @param destination Remote transport address.
     * @param data        Message bytes, valid during the call.
     * @param size        Message size.
     */
    void (*send)(void *context, nethernet_ice_path path, const nethernet_address *destination, const uint8_t *data,
                 size_t size);

    /**
     * @brief Reports a state change.
     *
     * @param context  Value of this structure.
     * @param state    New state.
     * @param path     Path of the selected pair when connected.
     * @param selected Address of the selected pair when connected; null otherwise.
     */
    void (*on_state)(void *context, nethernet_ice_state state, nethernet_ice_path path,
                     const nethernet_address *selected);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_ice_agent_callbacks;

/**
 * @brief Creates an agent.
 *
 * @param allocator      Provider of the agent; must outlive it.
 * @param role           Initial role; a role conflict with the peer may change it.
 * @param local          Local credentials; copied.
 * @param local_priority Priority of the local host candidate, used for peer-reflexive priorities.
 * @param callbacks      Callbacks; copied.
 * @param out_agent      Receives the agent, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_ice_agent_create(const nethernet_allocator *allocator, nethernet_ice_role role,
                                            const nethernet_ice_credentials *local, uint32_t local_priority,
                                            const nethernet_ice_agent_callbacks *callbacks,
                                            nethernet_ice_agent **out_agent);

/**
 * @brief Erases the keys and frees the agent.
 *
 * @param agent Agent; null is ignored.
 */
void nethernet_ice_agent_destroy(nethernet_ice_agent *agent);

/**
 * @brief Sets the peer credentials; checks start once they are known.
 *
 * @param agent  Agent.
 * @param remote Peer credentials; copied.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE when already set, or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_ice_agent_set_remote_credentials(nethernet_ice_agent *agent,
                                                            const nethernet_ice_credentials *remote);

/**
 * @brief Enables a path; every remote candidate known or added later is checked over it too. Pairs added while
 * checking join the checks; once connected the selected pair is kept.
 *
 * @param agent          Agent.
 * @param path           Path.
 * @param local_priority Priority of the local candidate of the path.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_LIMIT_REACHED when not every pair
 * fits.
 */
nethernet_status nethernet_ice_agent_add_path(nethernet_ice_agent *agent, nethernet_ice_path path,
                                              uint32_t local_priority);

/**
 * @brief Disables a path: its pairs stop and fail. The agent fails when the selected pair used it.
 *
 * @param agent Agent.
 * @param path  Path.
 */
void nethernet_ice_agent_remove_path(nethernet_ice_agent *agent, nethernet_ice_path path);

/**
 * @brief Adds a remote candidate to check over every enabled path; duplicates are ignored.
 *
 * @param agent     Agent.
 * @param candidate Remote candidate.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_LIMIT_REACHED.
 */
nethernet_status nethernet_ice_agent_add_remote_candidate(nethernet_ice_agent *agent,
                                                          const nethernet_ice_candidate *candidate);

/**
 * @brief Processes a received STUN message.
 *
 * @param agent  Agent.
 * @param path   Path the message arrived on.
 * @param source Sender address.
 * @param data   Message bytes.
 * @param size   Message size.
 * @param now_ms Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, or NETHERNET_STATUS_IDENTITY_REJECTED when the
 *         credentials do not match; rejected messages are dropped without an answer.
 */
nethernet_status nethernet_ice_agent_receive(nethernet_ice_agent *agent, nethernet_ice_path path,
                                             const nethernet_address *source, const uint8_t *data, size_t size,
                                             uint64_t now_ms);

/**
 * @brief Sends the checks and consent requests that are due.
 *
 * @param agent  Agent.
 * @param now_ms Current time.
 * @return Time of the next call, or UINT64_MAX when nothing is scheduled.
 */
uint64_t nethernet_ice_agent_poll(nethernet_ice_agent *agent, uint64_t now_ms);

/** @brief Returns the current state. */
nethernet_ice_state nethernet_ice_agent_state(const nethernet_ice_agent *agent);

/** @brief Returns the current role. */
nethernet_ice_role nethernet_ice_agent_role(const nethernet_ice_agent *agent);

/**
 * @brief Returns the address of the selected pair.
 *
 * @return Address, or null while no pair is selected.
 */
const nethernet_address *nethernet_ice_agent_selected(const nethernet_ice_agent *agent);

/** @brief Returns the path of the selected pair; meaningful once a pair is selected. */
nethernet_ice_path nethernet_ice_agent_selected_path(const nethernet_ice_agent *agent);

#endif /* NETHERNET_TRANSPORT_ICE_ICE_AGENT_H */
