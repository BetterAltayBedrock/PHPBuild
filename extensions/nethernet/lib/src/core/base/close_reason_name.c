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
 * @file close_reason_name.c
 * @brief Names of the session close reasons.
 */

#include "nethernet/close_reason.h"

#include "core/base/compiler_attributes.h"
#include "core/base/unknown_name.h"

static const char *const close_reason_names[] = {
    [NETHERNET_CLOSE_LOCAL] = "local",
    [NETHERNET_CLOSE_REMOTE] = "remote",
    [NETHERNET_CLOSE_TIMED_OUT] = "timed_out",
    [NETHERNET_CLOSE_UNREACHABLE] = "unreachable",
    [NETHERNET_CLOSE_HANDSHAKE_FAILED] = "handshake_failed",
    [NETHERNET_CLOSE_SIGNALING_FAILED] = "signaling_failed",
    [NETHERNET_CLOSE_IDENTITY_REJECTED] = "identity_rejected",
    [NETHERNET_CLOSE_PROTOCOL_VIOLATION] = "protocol_violation",
    [NETHERNET_CLOSE_OVERLOADED] = "overloaded",
    [NETHERNET_CLOSE_RUNTIME_SHUTDOWN] = "runtime_shutdown",
};

_Static_assert(NETHERNET_ARRAY_LENGTH(close_reason_names) == NETHERNET_CLOSE_REASON_COUNT,
               "every close reason needs a name");

const char *nethernet_close_reason_name(const nethernet_close_reason reason)
{
    const unsigned index = (unsigned)reason;

    if (index >= NETHERNET_ARRAY_LENGTH(close_reason_names)) {
        return NETHERNET_NAME_UNKNOWN;
    }

    return close_reason_names[index];
}
