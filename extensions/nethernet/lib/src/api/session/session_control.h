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
 * @file session_control.h
 * @brief Operations on sessions reserved to the signaling forms: creation, descriptions and failure.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_SESSION_SESSION_CONTROL_H
#define NETHERNET_API_SESSION_SESSION_CONTROL_H

#include <stdbool.h>
#include <stddef.h>

#include "nethernet/session.h"
#include "api/session/session_credentials.h"
#include "api/session/session_port.h"
#include "platform/runtime/worker_task.h"
#include "transport/ice/ice_candidate.h"

/** @brief Longest network ID kept by a session. */
#define NETHERNET_SESSION_NETWORK_ID_LIMIT 64u

/** @brief Internal observer told about the end of a session after the application. */
typedef struct nethernet_session_observer {
    /** @brief The session closed; called on its worker after on_closed. */
    void (*on_closed)(void *context, nethernet_session *session, nethernet_close_reason reason);

    /** @brief Argument of @c on_closed. */
    void *context;
} nethernet_session_observer;

/** @brief Parameters of a new session. */
typedef struct nethernet_session_setup {
    nethernet_session_port *port;               /**< Port carrying the session; its worker owns the session. */
    nethernet_session_credentials *credentials; /**< Shared credentials; the session takes a reference. */
    bool offerer;                               /**< Sends the offer and creates the channels. */
    nethernet_signaling_form form;              /**< Signaling form reported to the application. */
    const char *network_id;                     /**< Peer network ID, or null. */
    const nethernet_session_limits *limits;     /**< Limits, or null for the defaults. */
    const nethernet_session_events *events;     /**< Application callbacks; any of them may be null. */
    nethernet_session_observer observer;        /**< Internal observer; its callback may be null. */
    bool relay_only; /**< Announce and use only the relayed candidate of the port; until the allocation of the port is
                          ready the session has no path and waits for nethernet_session_refresh_paths(). */
} nethernet_session_setup;

/**
 * @brief Creates a session on the port's worker. Worker thread only.
 *
 * The library keeps the session until on_closed has run; applications take their own references with
 * nethernet_session_retain().
 *
 * @param setup       Parameters.
 * @param out_session Receives the session, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_session_create(const nethernet_session_setup *setup, nethernet_session **out_session);

/** @brief What the local description of a session carries besides its transport parameters. */
typedef struct nethernet_session_description {
    const char *identity; /**< Value of a=identity, or null. */
    bool trickle;         /**< Leave the candidates out and announce that they follow separately. */
} nethernet_session_description;

/**
 * @brief Writes the local description, with the port's candidates inline unless they trickle. Worker thread only.
 *
 * @param session     Session.
 * @param description Contents of the description.
 * @param buffer      Destination; may be null to measure.
 * @param capacity    Destination size.
 * @param out_size    Receives the length without terminator.
 * @return The statuses of nethernet_connection_describe().
 */
nethernet_status nethernet_session_describe(nethernet_session *session,
                                            const nethernet_session_description *description, char *buffer,
                                            size_t capacity, size_t *out_size);

/**
 * @brief Applies the remote description. Worker thread only.
 *
 * @param session Session.
 * @param text    Description.
 * @param size    Description size.
 * @return The statuses of nethernet_connection_apply_remote().
 */
nethernet_status nethernet_session_apply_remote(nethernet_session *session, const char *text, size_t size);

/**
 * @brief Adds a remote candidate received separately. Worker thread only.
 *
 * @param session Session.
 * @param text    Candidate line.
 * @param size    Line size.
 * @return The statuses of nethernet_connection_add_candidate().
 */
nethernet_status nethernet_session_add_remote_candidate(nethernet_session *session, const char *text, size_t size);

/**
 * @brief Copies the local candidates, for signaling forms that send them separately.
 *
 * @param session  Session.
 * @param out      Destination.
 * @param capacity Entries available.
 * @return Entries written.
 */
size_t nethernet_session_local_candidates(const nethernet_session *session, nethernet_ice_candidate *out,
                                          size_t capacity);

/**
 * @brief Lets a session that is still checking use the relay of its port once the allocation is ready. Worker
 * thread only.
 *
 * @param session Session.
 * @return True when the relay path was added by this call.
 */
bool nethernet_session_refresh_paths(nethernet_session *session);

/**
 * @brief Writes the local candidates as separate signal lines in the form of libwebrtc, one per line:
 * "candidate:<n> 1 udp <priority> <address> <port> typ <type> generation 0 ufrag <ufrag> network-id <n>
 * network-cost 0". Worker thread only.
 * @param session  Session.
 * @param buffer   Destination; lines are separated by a line feed and the text is terminated.
 * @param capacity Destination size.
 * @param out_size Receives the length without terminator, also when the destination is too small.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_session_candidate_lines(const nethernet_session *session, char *buffer, size_t capacity,
                                                   size_t *out_size);

/**
 * @brief Ends the session at once with @p reason. Worker thread only.
 *
 * @param session Session.
 * @param reason  Reason reported through on_closed.
 */
void nethernet_session_fail(nethernet_session *session, nethernet_close_reason reason);

/** @brief Returns true once on_closed was delivered. Any thread. */
bool nethernet_session_is_closed(const nethernet_session *session);

/** @brief Returns the worker that owns the session. */
nethernet_worker *nethernet_session_worker(const nethernet_session *session);

#endif /* NETHERNET_API_SESSION_SESSION_CONTROL_H */
