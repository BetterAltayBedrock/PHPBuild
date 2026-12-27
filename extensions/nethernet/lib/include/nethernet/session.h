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
 * @file session.h
 * @brief NetherNet sessions: the two data channels with one peer, whichever signaling form opened them.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SESSION_H
#define NETHERNET_SESSION_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/bytes.h"
#include "nethernet/channel.h"
#include "nethernet/close_reason.h"
#include "nethernet/linkage.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Opaque session handle. */
typedef struct nethernet_session nethernet_session;

/** @brief How the two peers exchanged their descriptions. */
typedef enum nethernet_signaling_form {
    NETHERNET_SIGNALING_ENDPOINT = 0, /**< HTTP or HTTPS request to the server address. */
    NETHERNET_SIGNALING_LAN = 1,      /**< UDP discovery on the local network. */
    NETHERNET_SIGNALING_XBOX = 2,     /**< Minecraft services WebSocket, addressed by network ID. */
} nethernet_signaling_form;

/** @brief Returns the stable name of a signaling form: "endpoint", "lan" or "xbox". Any thread. */
NETHERNET_API const char *nethernet_signaling_form_name(nethernet_signaling_form form);

/**
 * @brief Session callbacks.
 *
 * They run on the session's worker, never at the same time for one session, and must not block.
 */
typedef struct nethernet_session_events {
    /**
     * @brief Both channels are open; messages can be sent from now on.
     *
     * @param session Session.
     * @param user    Value of @c user.
     */
    void (*on_open)(nethernet_session *session, void *user);

    /**
     * @brief A complete message arrived.
     *
     * @param session Session.
     * @param channel Channel it arrived on.
     * @param data    Message bytes, valid during the call only.
     * @param size    Message size.
     * @param user    Value of @c user.
     */
    void (*on_message)(nethernet_session *session, nethernet_channel channel, const uint8_t *data, size_t size,
                       void *user);

    /**
     * @brief The send queue dropped to half its limit after a send returned NETHERNET_STATUS_WOULD_BLOCK.
     *
     * @param session Session.
     * @param user    Value of @c user.
     */
    void (*on_writable)(nethernet_session *session, void *user);

    /**
     * @brief Final callback, delivered exactly once, also when the session never opened.
     *
     * The handle stays valid after this call only while the application holds references taken with
     * nethernet_session_retain().
     *
     * @param session Session, or null when it could not be created after a dial or an accepted join.
     * @param reason  Why it closed.
     * @param user    Value of @c user.
     */
    void (*on_closed)(nethernet_session *session, nethernet_close_reason reason, void *user);

    /** @brief Value passed to every callback; nethernet_session_set_user() replaces it. */
    void *user;
} nethernet_session_events;

/** @brief Per-session limits. */
typedef struct nethernet_session_limits {
    uint32_t handshake_timeout_ms;        /**< Description applied to both channels open. Default 15000. */
    uint32_t close_timeout_ms;            /**< Longest graceful close. Default 3000. */
    uint32_t send_queue_limit_bytes;      /**< Payload queued before NETHERNET_STATUS_WOULD_BLOCK. Default 4 MiB. */
    uint32_t receive_window_bytes;        /**< Payload the peer may have in flight. Default 1 MiB. */
    uint32_t receive_message_limit_bytes; /**< Largest reliable message accepted. Default 2560000. */
    uint32_t max_message_size;            /**< SCTP message size announced to the peer. Default 262144. */
} nethernet_session_limits;

/** @brief Most parts accepted by nethernet_session_send_parts(). */
#define NETHERNET_SESSION_PART_LIMIT 16u

/** @brief Session counters. */
typedef struct nethernet_session_metrics {
    uint64_t round_trip_ms;     /**< Smoothed round trip time; zero before the first sample. */
    uint64_t send_queue_bytes;  /**< Payload queued and not yet acknowledged. */
    uint64_t messages_received; /**< Complete messages delivered. */
    uint64_t messages_sent;     /**< Messages accepted for sending. */
    uint64_t bytes_received;    /**< Payload delivered. */
    uint64_t bytes_sent;        /**< Payload accepted for sending. */
} nethernet_session_metrics;

/**
 * @brief Fills @p limits with the defaults.
 *
 * @param limits Limits to initialize; null is ignored.
 */
NETHERNET_API void nethernet_session_limits_init(nethernet_session_limits *limits);

/**
 * @brief Queues one message; the bytes are copied before the call returns. Any thread.
 *
 * @param session Session.
 * @param channel Channel.
 * @param data    Message bytes; may be null when @p size is zero.
 * @param size    Message size.
 * @return NETHERNET_STATUS_OK; NETHERNET_STATUS_WOULD_BLOCK when the send queue is full, retry after on_writable;
 *         NETHERNET_STATUS_MESSAGE_TOO_LARGE; NETHERNET_STATUS_CLOSED when the session is not open;
 *         NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_OUT_OF_MEMORY.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_session_send(nethernet_session *session,
                                                                          nethernet_channel channel, const void *data,
                                                                          size_t size);

/**
 * @brief Queues one message made of several parts, copied once. Any thread.
 *
 * @param session    Session.
 * @param channel    Channel.
 * @param parts      Parts in order.
 * @param part_count Number of parts, at most NETHERNET_SESSION_PART_LIMIT.
 * @return The statuses of nethernet_session_send().
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_session_send_parts(nethernet_session *session,
                                                                                nethernet_channel channel,
                                                                                const nethernet_bytes *parts,
                                                                                size_t part_count);

/**
 * @brief Starts a graceful close; on_closed follows with NETHERNET_CLOSE_LOCAL unless the session already ended.
 * Any thread.
 *
 * @param session Session.
 */
NETHERNET_API void nethernet_session_close(nethernet_session *session);

/**
 * @brief Keeps the handle valid beyond on_closed. Any thread.
 *
 * @param session Session.
 */
NETHERNET_API void nethernet_session_retain(nethernet_session *session);

/**
 * @brief Drops a reference taken with nethernet_session_retain(). Any thread.
 *
 * @param session Session; null is ignored.
 */
NETHERNET_API void nethernet_session_release(nethernet_session *session);

/**
 * @brief Replaces the value passed to the callbacks. Any thread.
 *
 * @param session Session.
 * @param user    New value.
 */
NETHERNET_API void nethernet_session_set_user(nethernet_session *session, void *user);

/** @brief Returns the value passed to the callbacks. Any thread. */
NETHERNET_API void *nethernet_session_user(const nethernet_session *session);

/** @brief Returns the signaling form that negotiated the session. Any thread. */
NETHERNET_API nethernet_signaling_form nethernet_session_form(const nethernet_session *session);

/**
 * @brief Returns the peer address of the selected ICE pair.
 *
 * Valid from on_open; call it from the session callbacks or after observing on_open.
 *
 * @param session Session.
 * @return Address; unspecified before on_open.
 */
NETHERNET_API nethernet_address nethernet_session_remote_address(const nethernet_session *session);

/**
 * @brief Returns the NetherNet network ID of the peer as text. Any thread.
 *
 * @param session Session.
 * @return Null-terminated identifier owned by the session; empty when unknown.
 */
NETHERNET_API const char *nethernet_session_network_id(const nethernet_session *session);

/**
 * @brief Reads the counters. Call it from the session callbacks or the session's worker.
 *
 * @param session     Session.
 * @param out_metrics Receives the counters.
 */
NETHERNET_API void nethernet_session_read_metrics(const nethernet_session *session,
                                                  nethernet_session_metrics *out_metrics);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_SESSION_H */
