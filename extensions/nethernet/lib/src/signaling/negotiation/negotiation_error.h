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
 * @file negotiation_error.h
 * @brief Codes carried by CONNECTERROR signals.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_NEGOTIATION_NEGOTIATION_ERROR_H
#define NETHERNET_SIGNALING_NEGOTIATION_NEGOTIATION_ERROR_H

/** @brief Failure reported to the peer of a negotiation, as numbered by the game. */
typedef enum nethernet_negotiation_error {
    NETHERNET_NEGOTIATION_ERROR_NONE = 0,                              /**< No error. */
    NETHERNET_NEGOTIATION_ERROR_DESTINATION_NOT_LOGGED_IN = 1,         /**< The peer is not signed in. */
    NETHERNET_NEGOTIATION_ERROR_NEGOTIATION_TIMEOUT = 2,               /**< The negotiation took too long. */
    NETHERNET_NEGOTIATION_ERROR_WRONG_TRANSPORT_VERSION = 3,           /**< Incompatible transport. */
    NETHERNET_NEGOTIATION_ERROR_FAILED_TO_CREATE_PEER_CONNECTION = 4,  /**< No connection could be created. */
    NETHERNET_NEGOTIATION_ERROR_ICE = 5,                               /**< Connectivity checks failed. */
    NETHERNET_NEGOTIATION_ERROR_CONNECT_REQUEST = 6,                   /**< The offer was refused. */
    NETHERNET_NEGOTIATION_ERROR_CONNECT_RESPONSE = 7,                  /**< The answer was refused. */
    NETHERNET_NEGOTIATION_ERROR_CANDIDATE_ADD = 8,                     /**< A candidate was refused. */
    NETHERNET_NEGOTIATION_ERROR_INACTIVITY_TIMEOUT = 9,                /**< The connection went silent. */
    NETHERNET_NEGOTIATION_ERROR_FAILED_TO_CREATE_OFFER = 10,           /**< No offer could be built. */
    NETHERNET_NEGOTIATION_ERROR_FAILED_TO_CREATE_ANSWER = 11,          /**< No answer could be built. */
    NETHERNET_NEGOTIATION_ERROR_FAILED_TO_SET_LOCAL_DESCRIPTION = 12,  /**< The local description failed. */
    NETHERNET_NEGOTIATION_ERROR_FAILED_TO_SET_REMOTE_DESCRIPTION = 13, /**< The remote description was invalid. */
    NETHERNET_NEGOTIATION_ERROR_TIMEOUT_WAITING_FOR_RESPONSE = 14,     /**< No answer arrived. */
    NETHERNET_NEGOTIATION_ERROR_TIMEOUT_WAITING_FOR_ACCEPT = 15,       /**< The host did not accept in time. */
    NETHERNET_NEGOTIATION_ERROR_INCOMING_CONNECTION_IGNORED = 16,      /**< The host declined the connection. */
    NETHERNET_NEGOTIATION_ERROR_SIGNALING_PARSING_FAILURE = 17,        /**< A signal could not be parsed. */
    NETHERNET_NEGOTIATION_ERROR_GENERIC_FAILURE = 35,                  /**< Any other failure. */
    NETHERNET_NEGOTIATION_ERROR_IDENTITY_NOT_ALLOWED = 37,             /**< The identity assertion was refused. */
} nethernet_negotiation_error;

#endif /* NETHERNET_SIGNALING_NEGOTIATION_NEGOTIATION_ERROR_H */
