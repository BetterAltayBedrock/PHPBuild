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
 * @file xbox_dial_record.h
 * @brief Record of an Xbox dial, shared by its two halves: the control half on the account worker (sign-in, token,
 * signaling) and the session half on the worker that carries the session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_DIAL_XBOX_DIAL_RECORD_H
#define NETHERNET_API_DIAL_XBOX_DIAL_RECORD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/xbox_dial.h"
#include "api/dial/dial_relay.h"
#include "api/session/reflexive_probe.h"
#include "api/session/relay_link.h"
#include "api/session/session_credentials.h"
#include "api/session/session_port.h"
#include "core/concurrency/atomic.h"
#include "core/timing/timer.h"
#include "platform/runtime/worker.h"
#include "security/crypto/digest.h"
#include "security/crypto/signing_key.h"
#include "signaling/xbox/service/xbox_multiplayer_token.h"
#include "signaling/xbox/service/xbox_signaling.h"

/** @brief Time host candidates are accepted after the answer. */
#define NETHERNET_XBOX_DIAL_CANDIDATE_WINDOW_MS 30000u

/** @brief Step of the control half. */
typedef enum nethernet_xbox_dial_step {
    NETHERNET_XBOX_DIAL_WAIT_SESSION = 0, /**< The session half is starting. */
    NETHERNET_XBOX_DIAL_WAIT_ACCOUNT,     /**< Waiting for the sign-in. */
    NETHERNET_XBOX_DIAL_WAIT_TOKEN,       /**< Waiting for the multiplayer token. */
    NETHERNET_XBOX_DIAL_WAIT_SIGNALING,   /**< Waiting for the signaling connection. */
    NETHERNET_XBOX_DIAL_WAIT_ANSWER,      /**< The offer is on its way. */
    NETHERNET_XBOX_DIAL_ANSWERED,         /**< The host answered; its candidates still arrive. */
    NETHERNET_XBOX_DIAL_FINISHED,         /**< The session closed. */
} nethernet_xbox_dial_step;

/** @brief What a note asks the other half to do. */
typedef enum nethernet_xbox_dial_note_kind {
    NETHERNET_XBOX_DIAL_NOTE_DESCRIBE = 0,    /**< Session half: write the offer and the candidates. */
    NETHERNET_XBOX_DIAL_NOTE_ANSWER,          /**< Session half: apply the answer in the note. */
    NETHERNET_XBOX_DIAL_NOTE_CANDIDATE,       /**< Session half: add the host candidate in the note. */
    NETHERNET_XBOX_DIAL_NOTE_SERVERS,         /**< Session half: use the servers in the note. */
    NETHERNET_XBOX_DIAL_NOTE_SEND_OFFER,      /**< Control half: send the offer in the note. */
    NETHERNET_XBOX_DIAL_NOTE_SEND_CANDIDATES, /**< Control half: send the candidate lines in the note. */
} nethernet_xbox_dial_note_kind;

/** @brief STUN and TURN servers the signaling service supplied, carried by a note. */
typedef struct nethernet_xbox_dial_servers {
    nethernet_ice_server_url urls[NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT]; /**< Servers for binding requests. */
    size_t url_count;                                                      /**< Entries used in @c urls. */
    nethernet_relay_server relays[NETHERNET_RELAY_SERVER_LIMIT];           /**< TURN servers with their credentials. */
    size_t relay_count;                                                    /**< Entries used in @c relays. */
} nethernet_xbox_dial_servers;

/** @brief What the caller of an Xbox dial asked for; written before the dial starts and read by both halves. */
typedef struct nethernet_xbox_dial_request {
    nethernet_xbox_dial_config config;                             /**< Settings. */
    char server[NETHERNET_SIGNALING_PEER_LIMIT + 1];               /**< Network ID of the host. */
    char own[NETHERNET_SIGNALING_PEER_LIMIT + 1];                  /**< Own network ID. */
    uint64_t connection_id;                                        /**< Connection ID of the offer. */
} nethernet_xbox_dial_request;

/** @brief State of the control half; it belongs to the account worker. */
typedef struct nethernet_xbox_dial_control {
    nethernet_xbox_dial_step step;                      /**< Progress. */
    bool offer_sent;                                    /**< The host knows the connection. */
    bool watching;                                      /**< The watcher is registered. */
    nethernet_xbox_account_watcher watcher;             /**< Waits for the sign-in. */
    nethernet_xbox_signaling *signaling;                /**< Signaling connection. */
    nethernet_multiplayer_token_request *token_request; /**< Token request in flight, or null. */
    nethernet_signing_key player_key;                   /**< Player key named by the token. */
    char *identity;                                     /**< Player identity attribute; the session half reads it once
                                                             the offer was asked for. */
    size_t identity_size;                               /**< Its length. */
    nethernet_timer timer;                              /**< Deadline, then end of the candidate window. */
} nethernet_xbox_dial_control;

/** @brief State of the session half; it belongs to the worker of the session. */
typedef struct nethernet_xbox_dial_transport {
    nethernet_dial_relay relay;                 /**< TURN settings. */
    nethernet_session_credentials *credentials; /**< DTLS credentials. */
    nethernet_session_port *port;               /**< UDP port. */
    nethernet_session *session;                 /**< Session, until it closed. */
    uint8_t fingerprint[NETHERNET_SHA256_SIZE]; /**< Certificate fingerprint; the control half reads it once started. */
} nethernet_xbox_dial_transport;

/** @brief Xbox dial; lives until its session closed and every note was handled. */
typedef struct nethernet_xbox_dial_job {
    nethernet_atomic_u32 references;         /**< The dial itself plus notes and requests in flight. */
    nethernet_atomic_u32 fail_reason;        /**< Close reason asked by the control half; zero for none. */
    nethernet_worker_task start_task;        /**< Start of the session half, then of the control half. */
    nethernet_worker_task close_task;        /**< Release of the session half, then of the control half. */
    nethernet_worker_task fail_task;         /**< Failure asked by the control half. */
    nethernet_xbox_account *account;         /**< Account; holds a reference. */
    nethernet_worker *control_worker;        /**< Account worker. */
    nethernet_worker *session_worker;        /**< Worker of the session. */
    nethernet_xbox_dial_request request;     /**< What was asked for. */
    nethernet_xbox_dial_control control;     /**< Control half. */
    nethernet_xbox_dial_transport transport; /**< Session half. */
} nethernet_xbox_dial_job;

/** @brief Adds a reference to the dial. Any thread. */
void nethernet_xbox_dial_retain(nethernet_xbox_dial_job *job);

/** @brief Drops a reference; the last one frees the dial and lets go of the account. Any thread. */
void nethernet_xbox_dial_release(nethernet_xbox_dial_job *job);

/**
 * @brief Sends a note to the other half; it holds a reference to the dial until it was handled.
 *
 * @param job    Dial.
 * @param worker Worker of the receiving half.
 * @param kind   Request.
 * @param data   Payload copied into the note, or null.
 * @param size   Payload size.
 * @return False without memory.
 */
bool nethernet_xbox_dial_note_post(nethernet_xbox_dial_job *job, nethernet_worker *worker,
                                   nethernet_xbox_dial_note_kind kind, const void *data, size_t size);

/**
 * @brief Asks the session half to fail the session; only the first request counts. Any thread.
 *
 * @param job    Dial.
 * @param reason Close reason; not NETHERNET_CLOSE_LOCAL.
 */
void nethernet_xbox_dial_request_fail(nethernet_xbox_dial_job *job, nethernet_close_reason reason);

/** @brief Starts the session half; task of the session worker. */
void nethernet_xbox_dial_session_start(nethernet_worker_task *task, nethernet_worker *worker);

/**
 * @brief Handles a note on the session half.
 *
 * @param job  Dial.
 * @param kind Request.
 * @param data Payload, writable.
 * @param size Payload size.
 */
void nethernet_xbox_dial_session_note(nethernet_xbox_dial_job *job, nethernet_xbox_dial_note_kind kind, void *data,
                                      size_t size);

/** @brief Starts the control half once the session exists; task of the account worker. */
void nethernet_xbox_dial_control_start(nethernet_worker_task *task, nethernet_worker *worker);

/** @brief Ends the control half after the session half let go of its part; task of the account worker. */
void nethernet_xbox_dial_control_finish(nethernet_worker_task *task, nethernet_worker *worker);

/**
 * @brief Handles a note on the control half.
 *
 * @param job  Dial.
 * @param kind Request.
 * @param data Payload.
 * @param size Payload size.
 */
void nethernet_xbox_dial_control_note(nethernet_xbox_dial_job *job, nethernet_xbox_dial_note_kind kind,
                                      const char *data, size_t size);

#endif /* NETHERNET_API_DIAL_XBOX_DIAL_RECORD_H */
