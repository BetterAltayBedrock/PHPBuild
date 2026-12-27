/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file close_reason.h
 * @brief Reasons a NetherNet session ends.
 */

#ifndef NETHERNET_CLOSE_REASON_H
#define NETHERNET_CLOSE_REASON_H

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Why a session closed; reported once, also when it never opened. */
typedef enum nethernet_close_reason {
    NETHERNET_CLOSE_LOCAL = 0,          /**< The application closed the session. */
    NETHERNET_CLOSE_REMOTE,             /**< The peer closed the session or one of its channels. */
    NETHERNET_CLOSE_TIMED_OUT,          /**< The peer stopped answering. */
    NETHERNET_CLOSE_UNREACHABLE,        /**< ICE found no working path. */
    NETHERNET_CLOSE_HANDSHAKE_FAILED,   /**< DTLS or SCTP setup failed or took too long. */
    NETHERNET_CLOSE_SIGNALING_FAILED,   /**< The offer and answer could not be exchanged. */
    NETHERNET_CLOSE_IDENTITY_REJECTED,  /**< The peer certificate or identity was not accepted. */
    NETHERNET_CLOSE_PROTOCOL_VIOLATION, /**< The peer sent data that breaks the protocol. */
    NETHERNET_CLOSE_OVERLOADED,         /**< A memory or queue limit was exceeded. */
    NETHERNET_CLOSE_RUNTIME_SHUTDOWN,   /**< The runtime is shutting down. */
    NETHERNET_CLOSE_REASON_COUNT,       /**< Number of reasons. */
} nethernet_close_reason;

/**
 * @brief Returns a stable lower-case name such as "timed_out".
 *
 * @param reason Reason.
 * @return Static string; "unknown" for values out of range.
 */
NETHERNET_API const char *nethernet_close_reason_name(nethernet_close_reason reason);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_CLOSE_REASON_H */
