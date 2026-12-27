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
 * @file turn_credentials.h
 * @brief Long-term credentials of a TURN allocation: user name, password, the realm and nonce chosen by the server and
 * the derived message integrity key (RFC 8489 section 9.2).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_TURN_TURN_CREDENTIALS_H
#define NETHERNET_TRANSPORT_TURN_TURN_CREDENTIALS_H

#include <stdbool.h>

#include "nethernet/status.h"
#include "security/crypto/hmac_key.h"
#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"

/** @brief Longest user name, password, realm or nonce kept, without terminator. */
#define NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT 255u

/** @brief Credentials; the key exists once the server named its realm. */
typedef struct nethernet_turn_credentials {
    char username[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1]; /**< User name. */
    char password[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1]; /**< Password. */
    char realm[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1];    /**< Realm of the server; empty until challenged. */
    char nonce[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1];    /**< Current nonce; empty until challenged. */
    nethernet_hmac_key key;                                  /**< HMAC-SHA1 key of MD5(user:realm:password). */
    bool keyed;                                              /**< @c key is imported. */
} nethernet_turn_credentials;

/**
 * @brief Prepares credentials without a challenge.
 *
 * @param credentials Credentials.
 * @param username    Terminated user name.
 * @param password    Terminated password.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_INVALID_ARGUMENT when a text is too long.
 */
nethernet_status nethernet_turn_credentials_init(nethernet_turn_credentials *credentials, const char *username,
                                                 const char *password);

/**
 * @brief Takes the realm and nonce of a 401 or 438 response and derives the key when the realm changed.
 *
 * @param credentials Credentials.
 * @param response    Error response carrying REALM and NONCE.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED when either is missing or too long, or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_turn_credentials_challenge(nethernet_turn_credentials *credentials,
                                                      const nethernet_stun_message *response);

/**
 * @brief Appends USERNAME, REALM, NONCE and MESSAGE-INTEGRITY; the message must be complete otherwise.
 *
 * @param credentials Challenged credentials.
 * @param writer      Message being written.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE before a challenge, or the statuses of
 *         nethernet_stun_writer_add_integrity().
 */
nethernet_status nethernet_turn_credentials_sign(const nethernet_turn_credentials *credentials,
                                                 nethernet_stun_writer *writer);

/**
 * @brief Checks the MESSAGE-INTEGRITY of a response.
 *
 * @param credentials Challenged credentials.
 * @param response    Parsed response.
 * @return True when the response carries a valid MESSAGE-INTEGRITY for the key.
 */
bool nethernet_turn_credentials_verify(const nethernet_turn_credentials *credentials,
                                       const nethernet_stun_message *response);

/**
 * @brief Erases the password and the key.
 *
 * @param credentials Credentials.
 */
void nethernet_turn_credentials_clear(nethernet_turn_credentials *credentials);

#endif /* NETHERNET_TRANSPORT_TURN_TURN_CREDENTIALS_H */
