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
 * @file xbox_sign_in_documents.h
 * @brief Bodies and answers of the sign-in chain: Microsoft account, Xbox Live device, SISU and XSTS tokens.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SIGN_IN_DOCUMENTS_H
#define NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SIGN_IN_DOCUMENTS_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "security/crypto/proof_key.h"

#define NETHERNET_XBOX_SECRET_LIMIT 8192u /**< Longest token kept. */
#define NETHERNET_XBOX_TEXT_LIMIT   256u  /**< Longest short text kept. */

/** @brief Authorization of the Xbox services, from the user hash and an XSTS token. */
#define NETHERNET_XBOX_AUTHORIZATION_FORMAT "XBL3.0 x=%s;%s"

/** @brief Seconds between polls when the service names none, and what each "slow_down" adds (RFC 8628). */
#define NETHERNET_LIVE_POLL_INTERVAL_S 5

/** @brief Answer of the device code request. */
typedef struct nethernet_live_device_code {
    char device_code[NETHERNET_XBOX_TEXT_LIMIT * 4];  /**< Code polled for the token. */
    char user_code[NETHERNET_XBOX_TEXT_LIMIT];        /**< Code the user enters. */
    char verification_uri[NETHERNET_XBOX_TEXT_LIMIT]; /**< Page where the user enters the code. */
    int64_t interval_s;                               /**< Polling interval. */
    int64_t expires_in_s;                             /**< Validity of the codes. */
} nethernet_live_device_code;

/** @brief Answer of the Microsoft account token endpoint. */
typedef struct nethernet_live_token {
    char access_token[NETHERNET_XBOX_SECRET_LIMIT];  /**< Access token; empty with an error. */
    char refresh_token[NETHERNET_XBOX_SECRET_LIMIT]; /**< Refresh token, possibly a new one. */
    int64_t expires_in_s;                            /**< Validity of the access token. */
    char error[64];                                  /**< OAuth error code, empty on success. */
} nethernet_live_token;

/** @brief An Xbox Live token with the claims used afterwards. */
typedef struct nethernet_xbox_token {
    char token[NETHERNET_XBOX_SECRET_LIMIT]; /**< Token. */
    int64_t not_after;                       /**< Unix time of expiry. */
    char user_hash[64];                      /**< Claim "uhs", for user tokens. */
    char xuid[32];                           /**< Claim "xid", for XSTS tokens. */
    char gamertag[64];                       /**< Claim "gtg", for XSTS tokens. */
} nethernet_xbox_token;

/** @brief Answer of SISU authorization. */
typedef struct nethernet_sisu_tokens {
    nethernet_xbox_token user;          /**< User token. */
    nethernet_xbox_token title;         /**< Title token. */
    nethernet_xbox_token authorization; /**< XSTS token for "http://xboxlive.com". */
} nethernet_sisu_tokens;

/** @brief Parameters of the device. */
typedef struct nethernet_xbox_device {
    const char *client_id;      /**< Microsoft application ID. */
    const char *device_type;    /**< Device type, such as "Android". */
    const char *device_version; /**< Device version. */
    const char *device_id;      /**< Device identifier in the form expected for the type. */
} nethernet_xbox_device;

/**
 * @brief Reads the answer of the device code request.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_live_device_code_read(const char *text, size_t size, nethernet_live_device_code *out);

/**
 * @brief Reads the answer of the token endpoint, successful or an OAuth error.
 *
 * @return NETHERNET_STATUS_OK when a token or an error code was read, NETHERNET_STATUS_MALFORMED otherwise.
 */
nethernet_status nethernet_live_token_read(const char *text, size_t size, nethernet_live_token *out);

/**
 * @brief Reads an Xbox Live token with its claims.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_xbox_token_read(const char *text, size_t size, nethernet_xbox_token *out);

/**
 * @brief Reads the answer of SISU authorization.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_sisu_tokens_read(const char *text, size_t size, nethernet_sisu_tokens *out);

/**
 * @brief Writes the body of the device token request.
 *
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_xbox_device_request_write(const nethernet_xbox_device *device, const nethernet_proof_key *key,
                                           char *out, size_t capacity);

/**
 * @brief Writes the body of SISU authorization.
 *
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_sisu_request_write(const nethernet_xbox_device *device, const nethernet_proof_key *key,
                                    const char *access_token, const char *device_token, char *out, size_t capacity);

/**
 * @brief Writes the body of an XSTS authorization for a relying party.
 *
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_xsts_request_write(const char *relying_party, const char *device_token, const char *title_token,
                                    const char *user_token, char *out, size_t capacity);

#endif /* NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SIGN_IN_DOCUMENTS_H */
