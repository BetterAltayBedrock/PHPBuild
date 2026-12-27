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
 * @file xbox_messaging_message.h
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

/**
 * @brief JSON-RPC messages of the Minecraft player messaging service: calls, replies and signals inside envelopes.
 */

#ifndef NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_MESSAGING_MESSAGE_H
#define NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_MESSAGING_MESSAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "core/json/json_reader.h"

#define NETHERNET_MESSAGING_ID_LIMIT    64u  /**< Longest request, message, player or network ID kept. */
#define NETHERNET_MESSAGING_TOKEN_LIMIT 256u /**< Values of one frame or of one inner message. */

#define NETHERNET_MESSAGING_METHOD_PING      "System_Ping_v1_0"        /**< Keep-alive call. */
#define NETHERNET_MESSAGING_METHOD_TURN_AUTH "Signaling_TurnAuth_v1_0" /**< Call that returns relay credentials. */

/** @brief What a frame of the service is. */
typedef enum nethernet_messaging_frame_kind {
    NETHERNET_MESSAGING_FRAME_RESULT = 0, /**< Successful answer to a call of the client. */
    NETHERNET_MESSAGING_FRAME_ERROR,      /**< Failed answer to a call of the client. */
    NETHERNET_MESSAGING_FRAME_RECEIVE,    /**< The service delivers envelopes from other players. */
    NETHERNET_MESSAGING_FRAME_PONG,       /**< Keep-alive of the service. */
    NETHERNET_MESSAGING_FRAME_UNKNOWN,    /**< A method this client does not serve. */
} nethernet_messaging_frame_kind;

/** @brief What an envelope carries. */
typedef enum nethernet_messaging_inner_kind {
    NETHERNET_MESSAGING_INNER_SIGNAL = 0, /**< Negotiation signal of another player. */
    NETHERNET_MESSAGING_INNER_DELIVERED,  /**< The other player received a message of this client. */
    NETHERNET_MESSAGING_INNER_ERROR,      /**< The service could not deliver a message of this client. */
    NETHERNET_MESSAGING_INNER_UNKNOWN,    /**< A method this client does not serve. */
} nethernet_messaging_inner_kind;

/** @brief Identifier of a JSON-RPC request, a number or a text. */
typedef struct nethernet_messaging_request_id {
    bool present;                                /**< False for notifications, which take no reply. */
    bool textual;                                /**< The identifier is @c text. */
    int64_t number;                              /**< Numeric identifier. */
    char text[NETHERNET_MESSAGING_ID_LIMIT + 1]; /**< Textual identifier. */
} nethernet_messaging_request_id;

/** @brief A parsed frame; it refers to the text given to nethernet_messaging_frame_read(). */
typedef struct nethernet_messaging_frame {
    nethernet_json_token tokens[NETHERNET_MESSAGING_TOKEN_LIMIT]; /**< Values of the frame. */
    nethernet_json_document document;                             /**< Their index. */
    nethernet_messaging_frame_kind kind;                          /**< What the frame is. */
    nethernet_messaging_request_id id;                            /**< Identifier of the call or of the request. */
    size_t result;                                                /**< Value of "result", or SIZE_MAX. */
    int64_t error_code;                                           /**< Value of "error.code" of a failed answer. */
    size_t envelopes;                                             /**< Envelope, or array of envelopes, or SIZE_MAX. */
} nethernet_messaging_frame;

/** @brief One envelope; the signal points into the buffer given to nethernet_messaging_envelope_read(). */
typedef struct nethernet_messaging_envelope {
    nethernet_messaging_inner_kind kind;               /**< What it carries. */
    char from[NETHERNET_MESSAGING_ID_LIMIT + 1];       /**< Messaging ID of the sender. */
    char id[NETHERNET_MESSAGING_ID_LIMIT + 1];         /**< Message ID given by the sender. */
    char network_id[NETHERNET_MESSAGING_ID_LIMIT + 1]; /**< Network ID of the sender, for signals. */
    char delivered[NETHERNET_MESSAGING_ID_LIMIT + 1];  /**< Message ID acknowledged, for delivery notifications. */
    int64_t error_code;                                /**< Failure code, for errors. */
    const char *signal;                                /**< Signal text, terminated. */
    size_t signal_size;                                /**< Its size. */
} nethernet_messaging_envelope;

/**
 * @brief Writes a call without parameters.
 *
 * @param id       Identifier of the call.
 * @param method   Method name.
 * @param out      Destination.
 * @param capacity Destination size.
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_messaging_call_write(int64_t id, const char *method, char *out, size_t capacity);

/**
 * @brief Writes the call that sends an inner message to another player.
 *
 * @param id         Identifier of the call.
 * @param to         Messaging ID of the receiver.
 * @param message_id Message ID, a UUID.
 * @param inner      Inner message.
 * @param inner_size Its size.
 * @param out        Destination.
 * @param capacity   Destination size.
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_messaging_send_write(int64_t id, const char *to, const char *message_id, const char *inner,
                                      size_t inner_size, char *out, size_t capacity);

/**
 * @brief Writes the inner message that carries a negotiation signal.
 *
 * @param network_id  Own network ID.
 * @param signal      Signal text.
 * @param signal_size Its size.
 * @param out         Destination.
 * @param capacity    Destination size.
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_messaging_signal_write(const char *network_id, const char *signal, size_t signal_size, char *out,
                                        size_t capacity);

/**
 * @brief Writes the inner message that acknowledges a received message.
 *
 * @param message_id Message ID of the envelope received.
 * @param out        Destination.
 * @param capacity   Destination size.
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_messaging_delivery_write(const char *message_id, char *out, size_t capacity);

/**
 * @brief Writes the reply to a request of the service: a null result, or "method not found".
 *
 * @param id       Identifier of the request; it must be present.
 * @param served   True when the method is served.
 * @param out      Destination.
 * @param capacity Destination size.
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_messaging_reply_write(const nethernet_messaging_request_id *id, bool served, char *out,
                                       size_t capacity);

/**
 * @brief Reads a frame.
 *
 * @param json Frame text; it must outlive @p out.
 * @param size Its size.
 * @param out  Receives the frame.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_messaging_frame_read(const char *json, size_t size, nethernet_messaging_frame *out);

/** @brief Returns the number of envelopes of a NETHERNET_MESSAGING_FRAME_RECEIVE frame, zero for other frames. */
size_t nethernet_messaging_envelope_count(const nethernet_messaging_frame *frame);

/**
 * @brief Reads one envelope of a NETHERNET_MESSAGING_FRAME_RECEIVE frame.
 *
 * @param frame    Frame.
 * @param position Envelope position, below nethernet_messaging_envelope_count().
 * @param buffer   Receives the inner message and the signal text.
 * @param capacity Buffer size.
 * @param out      Receives the envelope.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED for an envelope that cannot be read; the other positions
 *         stay readable.
 */
nethernet_status nethernet_messaging_envelope_read(const nethernet_messaging_frame *frame, size_t position,
                                                   char *buffer, size_t capacity, nethernet_messaging_envelope *out);

#endif /* NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_MESSAGING_MESSAGE_H */
