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
 * @file xbox_signature.h
 * @brief Signature header of Xbox Live requests: ES256 over the method, path, authorization and body (version 1).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SIGNATURE_H
#define NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SIGNATURE_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "security/crypto/proof_key.h"
#include "web/http/http_names.h"

#define NETHERNET_XBOX_SIGNATURE_TEXT_SIZE 105u /**< 104 base64 characters of the 76-byte signature plus terminator. */

/** @brief Header line of a signature; a printf format with the text of the signature as its argument. */
#define NETHERNET_XBOX_SIGNATURE_FORMAT "Signature: %s" NETHERNET_HTTP_LINE_END

/** @brief Start of the header line that names the version of the service contract. */
#define NETHERNET_XBOX_CONTRACT_HEADER "x-xbl-contract-version: "

/** @brief Request a signature covers. */
typedef struct nethernet_xbox_signed_request {
    int64_t unix_time_ns;      /**< Time of the services in nanoseconds since 1970. */
    const char *method;        /**< Request method. */
    const char *target;        /**< Request target: path and query. */
    const char *authorization; /**< Value of the Authorization header, or null. */
    const void *body;          /**< Request body; may be null when @c body_size is zero. */
    size_t body_size;          /**< Body size. */
} nethernet_xbox_signed_request;

/**
 * @brief Computes the value of the Signature header.
 *
 * @param allocator Provider of the temporary message.
 * @param key       Proof key of the device.
 * @param request   Request to sign.
 * @param out       Receives the base64 text, terminated.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_xbox_signature_compute(const nethernet_allocator *allocator, const nethernet_proof_key *key,
                                                  const nethernet_xbox_signed_request *request,
                                                  char out[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE]);

/**
 * @brief Returns the part of an absolute URL a signature covers: its path and query, or "/" without one.
 *
 * @param url URL with any scheme, terminated.
 * @return Pointer into @p url, or to a constant "/".
 */
const char *nethernet_xbox_signature_target(const char *url);

#endif /* NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SIGNATURE_H */
