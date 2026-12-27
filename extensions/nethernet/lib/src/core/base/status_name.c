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
 * @file status_name.c
 * @brief Stable names of the nethernet_status codes.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "nethernet/status.h"

#include "core/base/compiler_attributes.h"
#include "core/base/unknown_name.h"

static const char *const status_names[] = {
    [NETHERNET_STATUS_OK] = "ok",
    [NETHERNET_STATUS_INVALID_ARGUMENT] = "invalid_argument",
    [NETHERNET_STATUS_INVALID_STATE] = "invalid_state",
    [NETHERNET_STATUS_BUFFER_TOO_SMALL] = "buffer_too_small",
    [NETHERNET_STATUS_MESSAGE_TOO_LARGE] = "message_too_large",
    [NETHERNET_STATUS_OUT_OF_MEMORY] = "out_of_memory",
    [NETHERNET_STATUS_LIMIT_REACHED] = "limit_reached",
    [NETHERNET_STATUS_WOULD_BLOCK] = "would_block",
    [NETHERNET_STATUS_CLOSED] = "closed",
    [NETHERNET_STATUS_TIMED_OUT] = "timed_out",
    [NETHERNET_STATUS_UNREACHABLE] = "unreachable",
    [NETHERNET_STATUS_CONNECTION_REFUSED] = "connection_refused",
    [NETHERNET_STATUS_CONNECTION_RESET] = "connection_reset",
    [NETHERNET_STATUS_ADDRESS_IN_USE] = "address_in_use",
    [NETHERNET_STATUS_HANDSHAKE_FAILED] = "handshake_failed",
    [NETHERNET_STATUS_SIGNALING_FAILED] = "signaling_failed",
    [NETHERNET_STATUS_IDENTITY_REJECTED] = "identity_rejected",
    [NETHERNET_STATUS_AUTH_FAILED] = "auth_failed",
    [NETHERNET_STATUS_MALFORMED] = "malformed",
    [NETHERNET_STATUS_CRYPTO_FAILURE] = "crypto_failure",
    [NETHERNET_STATUS_SYSTEM_FAILURE] = "system_failure",
    [NETHERNET_STATUS_NOT_FOUND] = "not_found",
};

_Static_assert(NETHERNET_ARRAY_LENGTH(status_names) == NETHERNET_STATUS_COUNT, "every status needs a name");

const char *nethernet_status_name(const nethernet_status status)
{
    const unsigned index = (unsigned)status;

    if (index >= NETHERNET_ARRAY_LENGTH(status_names)) {
        return NETHERNET_NAME_UNKNOWN;
    }

    return status_names[index];
}
