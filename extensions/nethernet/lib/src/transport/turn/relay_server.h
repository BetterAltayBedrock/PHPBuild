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
 * @file relay_server.h
 * @brief TURN server an allocation is requested from: address, credentials and TLS profile.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_TURN_RELAY_SERVER_H
#define NETHERNET_TRANSPORT_TURN_RELAY_SERVER_H

#include "nethernet/allocator.h"
#include "nethernet/relay.h"
#include "nethernet/status.h"
#include "security/tls/tls_profile.h"
#include "transport/ice/ice_server_url.h"
#include "transport/turn/turn_credentials.h"

/** @brief TURN server and its long-term credentials. */
typedef struct nethernet_relay_server {
    nethernet_ice_server_url url;                            /**< Host, port and transport. */
    char username[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1]; /**< User name. */
    char password[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1]; /**< Password. */
    nethernet_tls_profile *tls; /**< Client profile for a TLS or DTLS server; null trusts the system authorities. A link
                                     that learns the server becomes one more holder of it. */
} nethernet_relay_server;

/**
 * @brief Builds a server from a "turn:" or "turns:" URL and its credentials.
 *
 * @param url      Terminated URL.
 * @param username Terminated user name.
 * @param password Terminated password.
 * @param out      Receives the server.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_INVALID_ARGUMENT for another scheme or transport, a malformed URL or
 *         credentials longer than NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT.
 */
nethernet_status nethernet_relay_server_parse(const char *url, const char *username, const char *password,
                                              nethernet_relay_server *out);

/**
 * @brief Builds a server from the settings of an application, creating the TLS profile its authorities need.
 *
 * @param allocator   Provider of the profile; must outlive it.
 * @param settings    Server settings.
 * @param out         Receives the server.
 * @param out_profile Receives the profile, which the caller destroys when it no longer adds the server to links,
 *                    or null when the server needs none.
 * @return The statuses of nethernet_relay_server_parse() or nethernet_tls_profile_create_client().
 */
nethernet_status nethernet_relay_server_load(const nethernet_allocator *allocator,
                                             const nethernet_turn_server *settings, nethernet_relay_server *out,
                                             nethernet_tls_profile **out_profile);

#endif /* NETHERNET_TRANSPORT_TURN_RELAY_SERVER_H */
