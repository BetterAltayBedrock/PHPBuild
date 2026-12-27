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
 * @file ice_server_url.h
 * @brief Reading of STUN and TURN server URLs (RFC 7064, RFC 7065) for reflexive address discovery.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_ICE_SERVER_URL_H
#define NETHERNET_TRANSPORT_ICE_ICE_SERVER_URL_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/status.h"

/** @brief Longest host name kept, without terminator. */
#define NETHERNET_ICE_SERVER_HOST_LIMIT 253u

/** @brief Port used when a "stun:" or "turn:" URL names none. */
#define NETHERNET_ICE_SERVER_DEFAULT_PORT 3478u

/** @brief Port used when a "turns:" URL names none. */
#define NETHERNET_ICE_SERVER_DEFAULT_TLS_PORT 5349u

/** @brief Transport between this host and the server. */
typedef enum nethernet_ice_transport {
    NETHERNET_ICE_TRANSPORT_UDP = 0, /**< Datagrams. */
    NETHERNET_ICE_TRANSPORT_TCP,     /**< TCP stream; TURN only. */
    NETHERNET_ICE_TRANSPORT_TLS,     /**< TLS over TCP; TURN only. */
    NETHERNET_ICE_TRANSPORT_DTLS,    /**< DTLS over UDP; TURN only. */
} nethernet_ice_transport;

/** @brief Server named by a URL. */
typedef struct nethernet_ice_server_url {
    char host[NETHERNET_ICE_SERVER_HOST_LIMIT + 1]; /**< Host name or address literal, without brackets; terminated. */
    uint16_t port;                                  /**< Port. */
    nethernet_ice_transport transport;              /**< Transport to the server. */
    bool relay;                                     /**< The URL names a TURN server. */
} nethernet_ice_server_url;

/**
 * @brief Reads "stun:host[:port]", "turn:host[:port][?transport=udp|tcp]" or "turns:host[:port][?transport=tcp|udp]"
 * (RFC 7064 and RFC 7065). IPv6 literals are written in brackets.
 *
 * @param url Terminated URL.
 * @param out Receives the server.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT for other schemes or transports, or
 * NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_ice_server_url_parse(const char *url, nethernet_ice_server_url *out);

/**
 * @brief Reports whether two URLs name the same server over the same transport.
 *
 * @param left  One server.
 * @param right Another server.
 * @return True when host, port and transport match.
 */
bool nethernet_ice_server_url_same(const nethernet_ice_server_url *left, const nethernet_ice_server_url *right);

#endif /* NETHERNET_TRANSPORT_ICE_ICE_SERVER_URL_H */
