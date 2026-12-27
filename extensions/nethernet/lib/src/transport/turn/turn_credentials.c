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
 * @file turn_credentials.c
 * @brief Long-term credentials of a TURN allocation.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/turn/turn_credentials.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "security/crypto/digest.h"
#include "security/crypto/secure_zero.h"
#include "transport/turn/turn_constants.h"

static bool credentials_copy(char *out, const char *text)
{
    const size_t size = text != NULL ? nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT) : 0;

    if (text == NULL || size > NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT) {
        return false;
    }

    memcpy(out, text, size + 1);

    return true;
}

static bool credentials_take(const nethernet_stun_message *message, const uint16_t attribute, char *out)
{
    const uint8_t *value = NULL;
    size_t size = 0;

    if (!nethernet_stun_message_find(message, attribute, &value, &size) || size == 0 ||
        size > NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT || memchr(value, '\0', size) != NULL) {
        return false;
    }

    memcpy(out, value, size);
    out[size] = '\0';

    return true;
}

nethernet_status nethernet_turn_credentials_init(nethernet_turn_credentials *credentials, const char *username,
                                                 const char *password)
{
    memset(credentials, 0, sizeof(*credentials));

    if (!credentials_copy(credentials->username, username) || !credentials_copy(credentials->password, password)) {
        nethernet_turn_credentials_clear(credentials);

        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_turn_credentials_challenge(nethernet_turn_credentials *credentials,
                                                      const nethernet_stun_message *response)
{
    char realm[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1];
    char nonce[NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1];

    if (!credentials_take(response, NETHERNET_TURN_ATTRIBUTE_REALM, realm) ||
        !credentials_take(response, NETHERNET_TURN_ATTRIBUTE_NONCE, nonce)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    memcpy(credentials->nonce, nonce, sizeof(nonce));

    if (credentials->keyed && strcmp(realm, credentials->realm) == 0) {
        return NETHERNET_STATUS_OK;
    }

    /* The key is MD5(username ":" realm ":" password), used as an HMAC-SHA1 key. */
    char joined[(3 * NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT) + 3];
    const size_t user_size = NETHERNET_ARRAY_TEXT_LENGTH(credentials->username);
    const size_t realm_size = nethernet_bounded_length(realm, NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT);
    const size_t password_size = nethernet_bounded_length(credentials->password, NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT);
    memcpy(joined, credentials->username, user_size);
    joined[user_size] = ':';
    memcpy(joined + user_size + 1, realm, realm_size);
    joined[user_size + 1 + realm_size] = ':';
    memcpy(joined + user_size + 2 + realm_size, credentials->password, password_size);
    const size_t joined_size = user_size + 2 + realm_size + password_size;
    uint8_t digest[NETHERNET_MD5_SIZE];
    nethernet_status status = nethernet_digest_md5(joined, joined_size, digest);
    nethernet_secure_zero(joined, sizeof(joined));

    if (status == NETHERNET_STATUS_OK) {
        nethernet_hmac_key_destroy(&credentials->key);
        credentials->keyed = false;
        status = nethernet_hmac_key_import_sha1(&credentials->key, digest, sizeof(digest));
    }

    nethernet_secure_zero(digest, sizeof(digest));

    if (status != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    memcpy(credentials->realm, realm, sizeof(realm));
    credentials->keyed = true;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_turn_credentials_sign(const nethernet_turn_credentials *credentials,
                                                 nethernet_stun_writer *writer)
{
    if (!credentials->keyed) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    nethernet_stun_writer_add(writer, NETHERNET_STUN_ATTRIBUTE_USERNAME, credentials->username,
                              NETHERNET_ARRAY_TEXT_LENGTH(credentials->username));
    nethernet_stun_writer_add(writer, NETHERNET_TURN_ATTRIBUTE_REALM, credentials->realm,
                              NETHERNET_ARRAY_TEXT_LENGTH(credentials->realm));
    nethernet_stun_writer_add(writer, NETHERNET_TURN_ATTRIBUTE_NONCE, credentials->nonce,
                              NETHERNET_ARRAY_TEXT_LENGTH(credentials->nonce));

    return nethernet_stun_writer_add_integrity(writer, &credentials->key);
}

bool nethernet_turn_credentials_verify(const nethernet_turn_credentials *credentials,
                                       const nethernet_stun_message *response)
{
    return credentials->keyed && nethernet_stun_message_check_integrity(response, &credentials->key);
}

void nethernet_turn_credentials_clear(nethernet_turn_credentials *credentials)
{
    if (credentials->keyed) {
        nethernet_hmac_key_destroy(&credentials->key);
    }

    nethernet_secure_zero(credentials, sizeof(*credentials));
}
