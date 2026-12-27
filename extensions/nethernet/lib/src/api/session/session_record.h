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
 * @file session_record.h
 * @brief Internal layout of a session and the functions shared by its source files.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_API_SESSION_SESSION_RECORD_H
#define NETHERNET_API_SESSION_SESSION_RECORD_H

#include "api/session/session_control.h"
#include "core/concurrency/atomic.h"
#include "core/timing/timer.h"
#include "transport/connection/connection.h"

/** @brief Session. */
struct nethernet_session {
    nethernet_atomic_u32 references;                         /**< Library reference plus application and task
                                                                  references. */
    nethernet_atomic_u32 open;                               /**< Set when both channels opened. */
    nethernet_atomic_u32 closed;                             /**< Set when on_closed is delivered. */
    nethernet_atomic_u32 close_requested;                    /**< nethernet_session_close() was called. */
    nethernet_atomic_u32 wants_writable;                     /**< A send was refused for lack of room. */
    nethernet_atomic_u64 queued_bytes;                       /**< Payload posted from other threads and not yet sent. */
    nethernet_atomic_u64 buffered_bytes;                     /**< Payload in the SCTP queue at the last update. */
    nethernet_atomic_u64 reliable_limit;                     /**< Largest reliable message, known from on_open. */
    nethernet_atomic_u64 unreliable_limit;                   /**< Largest unreliable message, known from on_open. */
    nethernet_atomic_pointer user;                           /**< Value passed to the callbacks. */
    const nethernet_allocator *allocator;                    /**< Provider of the session and its tasks. */
    nethernet_worker *worker;                                /**< Owner thread. */
    nethernet_session_port *port;                            /**< Port carrying the datagrams. */
    nethernet_session_credentials *credentials;              /**< Shared credentials. */
    nethernet_connection *connection;                        /**< Protocol stack. */
    nethernet_session_port_endpoint endpoint;                /**< Routes of the session in the port. */
    bool attached;                                           /**< The endpoint is attached to the port. */
    bool relay_only;                                         /**< Only the relayed candidate is used. */
    bool relay_added;                                        /**< The relay path takes part in the checks. */
    nethernet_timer timer;                                   /**< Next deadline of the connection. */
    nethernet_session_events events;                         /**< Application callbacks. */
    nethernet_session_observer observer;                     /**< Internal observer. */
    nethernet_session_limits limits;                         /**< Limits. */
    nethernet_signaling_form form;                           /**< Signaling form. */
    nethernet_address remote;                                /**< Peer address once open. */
    char network_id[NETHERNET_SESSION_NETWORK_ID_LIMIT + 1]; /**< Peer network ID. */
    nethernet_worker_operation operation;                    /**< Closes the session with the runtime. */
    nethernet_worker_task close_task;                        /**< Close requested from another thread. */
    nethernet_worker_task finish_task;                       /**< Drops the library reference after on_closed. */
    nethernet_worker_task destroy_task;                      /**< Frees the session on its worker. */
};

/** @brief Returns the current monotonic time. */
uint64_t nethernet_session_now(void);

/** @brief Refreshes the queue snapshot, reports writability and re-arms the timer. Worker thread only. */
void nethernet_session_after_activity(nethernet_session *session);

/** @brief Sends on the worker thread after admission. */
nethernet_status nethernet_session_send_on_worker(nethernet_session *session, nethernet_channel channel,
                                                  const nethernet_sctp_payload_part *parts, size_t part_count);

#endif /* NETHERNET_API_SESSION_SESSION_RECORD_H */
