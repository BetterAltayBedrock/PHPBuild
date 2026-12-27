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
 * @file xbox_signaling_message.h
 * @brief JSON messages of the Minecraft signaling service: signals between network IDs, relay credentials and acks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SIGNALING_MESSAGE_H
#define NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SIGNALING_MESSAGE_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "core/json/json_reader.h"
#include "transport/ice/ice_server_url.h"
#include "transport/turn/relay_server.h"

#define NETHERNET_SIGNALING_PEER_LIMIT  64u  /**< Longest network ID kept. */
#define NETHERNET_ICE_SERVER_LIMIT      8u   /**< Relay servers kept. */
#define NETHERNET_ICE_SERVER_URL_LIMIT  4u   /**< Addresses kept per relay server. */
#define NETHERNET_ICE_SERVER_TEXT_LIMIT 256u /**< Longest address, user name or password kept. */

/** @brief Message type. */
typedef enum nethernet_signaling_message_type {
    NETHERNET_SIGNALING_MESSAGE_PING = 0,        /**< Keep-alive sent by the client; errors use the same number. */
    NETHERNET_SIGNALING_MESSAGE_SIGNAL = 1,      /**< Negotiation signal to or from another network ID. */
    NETHERNET_SIGNALING_MESSAGE_CREDENTIALS = 2, /**< Relay credentials sent by the service. */
    NETHERNET_SIGNALING_MESSAGE_ACCEPTED = 3,    /**< The service accepted a signal. */
    NETHERNET_SIGNALING_MESSAGE_DELIVERED = 4,   /**< The service delivered a signal. */
} nethernet_signaling_message_type;

/** @brief Decoded message; text points into the reader's buffer. */
typedef struct nethernet_signaling_message {
    int64_t type;                                  /**< nethernet_signaling_message_type value. */
    char from[NETHERNET_SIGNALING_PEER_LIMIT + 1]; /**< Sender network ID, or "Server". */
    char *text;                                    /**< Unescaped "Message" member, terminated. */
    size_t text_size;                              /**< Its size. */
} nethernet_signaling_message;

/** @brief One relay server. */
typedef struct nethernet_ice_server {
    char urls[NETHERNET_ICE_SERVER_URL_LIMIT][NETHERNET_ICE_SERVER_TEXT_LIMIT]; /**< "stun:" and "turn:" addresses. */
    size_t url_count;                                                           /**< Addresses used. */
    char username[NETHERNET_ICE_SERVER_TEXT_LIMIT];                             /**< User name. */
    char password[NETHERNET_ICE_SERVER_TEXT_LIMIT];                             /**< Password. */
} nethernet_ice_server;

/** @brief Relay credentials. */
typedef struct nethernet_ice_servers {
    int64_t expires_in_s;                                     /**< Validity of the credentials. */
    size_t count;                                             /**< Servers used. */
    nethernet_ice_server servers[NETHERNET_ICE_SERVER_LIMIT]; /**< Servers. */
} nethernet_ice_servers;

/**
 * @brief Writes a message addressed to a network ID, or a ping when @p type is NETHERNET_SIGNALING_MESSAGE_PING.
 *
 * @param type       Message type.
 * @param to         Receiver network ID, ignored for pings.
 * @param text       Signal text, ignored for pings.
 * @param text_size  Its size.
 * @param message_id Message ID, a UUID, ignored for pings.
 * @param out        Destination.
 * @param capacity   Destination size.
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_signaling_message_write(nethernet_signaling_message_type type, const char *to, const char *text,
                                         size_t text_size, const char *message_id, char *out, size_t capacity);

/**
 * @brief Reads a message.
 *
 * @param json      Message text.
 * @param size      Its size.
 * @param buffer    Receives the unescaped "Message" member.
 * @param capacity  Buffer size.
 * @param out       Receives the fields.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_signaling_message_read(const char *json, size_t size, char *buffer, size_t capacity,
                                                  nethernet_signaling_message *out);

/**
 * @brief Reads relay credentials from the "Message" member of a credentials message.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_ice_servers_read(const char *json, size_t size, nethernet_ice_servers *out);

/**
 * @brief Reads relay credentials from an object of a parsed document.
 *
 * @param document Document.
 * @param object   Index of the object with "ExpirationInSeconds" and "TurnAuthServers".
 * @param out      Receives the credentials.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED when @p object is not an object.
 */
nethernet_status nethernet_ice_servers_read_value(const nethernet_json_document *document, size_t object,
                                                  nethernet_ice_servers *out);

/**
 * @brief Collects the distinct servers of relay credentials that answer Binding requests over UDP.
 *
 * @param servers  Credentials.
 * @param out      Destination.
 * @param capacity Entries available.
 * @return Entries written; addresses with TLS or TCP transports and unreadable addresses are skipped.
 */
size_t nethernet_ice_servers_binding_urls(const nethernet_ice_servers *servers, nethernet_ice_server_url *out,
                                          size_t capacity);

/**
 * @brief Collects the distinct TURN servers over UDP of relay credentials, each with its user name and password.
 *
 * @param servers  Credentials.
 * @param out      Destination.
 * @param capacity Entries available.
 * @return Entries written; other addresses are skipped.
 */
size_t nethernet_ice_servers_relays(const nethernet_ice_servers *servers, nethernet_relay_server *out, size_t capacity);

#endif /* NETHERNET_SIGNALING_XBOX_SERVICE_XBOX_SIGNALING_MESSAGE_H */
