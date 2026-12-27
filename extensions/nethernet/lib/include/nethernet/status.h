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
 * @file status.h
 * @brief Result codes returned by every fallible libnethernet function.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_STATUS_H
#define NETHERNET_STATUS_H

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

/**
 * @brief Outcome of an operation.
 *
 * Values are stable across releases; new codes are only appended before NETHERNET_STATUS_COUNT.
 */
typedef enum nethernet_status {
    NETHERNET_STATUS_OK = 0,             /**< The operation succeeded. */
    NETHERNET_STATUS_INVALID_ARGUMENT,   /**< An argument is null, out of range or inconsistent. */
    NETHERNET_STATUS_INVALID_STATE,      /**< The object is not in a state that allows the operation. */
    NETHERNET_STATUS_BUFFER_TOO_SMALL,   /**< The output buffer cannot hold the result. */
    NETHERNET_STATUS_MESSAGE_TOO_LARGE,  /**< A message exceeds the size the channel or datagram allows. */
    NETHERNET_STATUS_OUT_OF_MEMORY,      /**< The memory provider or the memory budget refused memory. */
    NETHERNET_STATUS_LIMIT_REACHED,      /**< A configured limit (sessions, joins, queue) was reached. */
    NETHERNET_STATUS_WOULD_BLOCK,        /**< The operation cannot proceed now; retry when notified. */
    NETHERNET_STATUS_CLOSED,             /**< The object was closed. */
    NETHERNET_STATUS_TIMED_OUT,          /**< The peer did not answer in time. */
    NETHERNET_STATUS_UNREACHABLE,        /**< No network path to the peer exists. */
    NETHERNET_STATUS_CONNECTION_REFUSED, /**< The peer refused the connection. */
    NETHERNET_STATUS_CONNECTION_RESET,   /**< The peer reset the connection. */
    NETHERNET_STATUS_ADDRESS_IN_USE,     /**< The local address is already bound. */
    NETHERNET_STATUS_HANDSHAKE_FAILED,   /**< DTLS, TLS or SCTP setup failed. */
    NETHERNET_STATUS_SIGNALING_FAILED,   /**< Session negotiation through a signaling form failed. */
    NETHERNET_STATUS_IDENTITY_REJECTED,  /**< An identity assertion is missing, invalid or not trusted. */
    NETHERNET_STATUS_AUTH_FAILED,        /**< Xbox Live or PlayFab sign-in failed. */
    NETHERNET_STATUS_MALFORMED,          /**< Received or loaded data does not follow its format. */
    NETHERNET_STATUS_CRYPTO_FAILURE,     /**< A cryptographic operation failed. */
    NETHERNET_STATUS_SYSTEM_FAILURE,     /**< An operating system call failed. */
    NETHERNET_STATUS_NOT_FOUND,          /**< The named object does not exist. */
    NETHERNET_STATUS_COUNT,              /**< Number of status codes; not a valid status. */
} nethernet_status;

/**
 * @brief Returns a stable lowercase identifier for a status, such as "would_block".
 *
 * @param status Status to describe.
 * @return Static string; "unknown" for values outside the enumeration. Never null.
 */
NETHERNET_API const char *nethernet_status_name(nethernet_status status);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_STATUS_H */
