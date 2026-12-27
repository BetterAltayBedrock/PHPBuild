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
 * @file close_reason_name.c
 * @brief Names of the session close reasons.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
