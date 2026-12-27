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
 * @file xbox_signature.c
 * @brief Signature header of Xbox Live requests: ES256 over the method, path, authorization and body (version 1).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/account/xbox_signature.h"

#include <string.h>

#include "core/encoding/base64.h"
#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "security/crypto/secure_zero.h"
#include "web/http/http_url.h"

#define XBOX_SIGNATURE_VERSION     1u
#define XBOX_FILETIME_EPOCH        116444736000000000LL
#define XBOX_SIGNATURE_PREFIX_SIZE 12u

static size_t signature_put(uint8_t *out, const size_t offset, const void *data, const size_t size)
{
    if (out != NULL && size > 0) {
        memcpy(out + offset, data, size);
    }

    return offset + size + 1;
}

/* version || 0 || filetime || 0 || method || 0 || target || 0 || authorization || 0 || body || 0 */
static size_t signature_message(uint8_t *out, const uint8_t prefix[XBOX_SIGNATURE_PREFIX_SIZE],
                                const nethernet_xbox_signed_request *request)
{
    const size_t authorization_size =
        request->authorization != NULL ? nethernet_bounded_length(request->authorization, NETHERNET_TEXT_LIMIT) : 0;
    size_t offset = signature_put(out, 0, prefix, 4);
    offset = signature_put(out, offset, prefix + 4, 8);
    offset = signature_put(out, offset, request->method,
                           nethernet_bounded_length(request->method, NETHERNET_TEXT_LIMIT));
    offset = signature_put(out, offset, request->target,
                           nethernet_bounded_length(request->target, NETHERNET_TEXT_LIMIT));
    offset = signature_put(out, offset, request->authorization, authorization_size);

    return signature_put(out, offset, request->body, request->body_size);
}

nethernet_status nethernet_xbox_signature_compute(const nethernet_allocator *allocator, const nethernet_proof_key *key,
                                                  const nethernet_xbox_signed_request *request,
                                                  char out[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE])
{
    uint8_t prefix[XBOX_SIGNATURE_PREFIX_SIZE];
    const uint64_t filetime = (uint64_t)((request->unix_time_ns / 100) + XBOX_FILETIME_EPOCH);

    for (size_t index = 0; index < 4; ++index) {
        prefix[index] = (uint8_t)(XBOX_SIGNATURE_VERSION >> (24 - (8 * index)));
    }

    for (size_t index = 0; index < 8; ++index) {
        prefix[4 + index] = (uint8_t)(filetime >> (56 - (8 * index)));
    }

    const size_t size = signature_message(NULL, prefix, request);
    uint8_t *message = nethernet_allocate_zeroed(allocator, size, 1);

    if (message == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    (void)signature_message(message, prefix, request);
    uint8_t signature[XBOX_SIGNATURE_PREFIX_SIZE + NETHERNET_PROOF_KEY_SIGNATURE_SIZE];
    memcpy(signature, prefix, sizeof(prefix));
    const nethernet_status status = nethernet_proof_key_sign(key, message, size,
                                                             signature + XBOX_SIGNATURE_PREFIX_SIZE);
    nethernet_secure_zero(message, size);
    nethernet_release(allocator, message, size);

    if (status == NETHERNET_STATUS_OK) {
        const size_t written = nethernet_base64_encode(signature, sizeof(signature), NETHERNET_BASE64_STANDARD, out,
                                                       NETHERNET_XBOX_SIGNATURE_TEXT_SIZE - 1);
        out[written] = '\0';
    }

    return status;
}

const char *nethernet_xbox_signature_target(const char *url)
{
    const char *authority = strstr(url, NETHERNET_URL_AUTHORITY);
    const char *start = authority != NULL ? authority + NETHERNET_LITERAL_LENGTH(NETHERNET_URL_AUTHORITY) : url;
    const char *path = strchr(start, '/');

    return path != NULL ? path : "/";
}
