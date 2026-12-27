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
 * @file xbox_service_documents.h
 * @brief Bodies and answers of PlayFab sign-in and of the Minecraft session and multiplayer token services.
 */

#ifndef NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SERVICE_DOCUMENTS_H
#define NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SERVICE_DOCUMENTS_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "security/crypto/random_uuid.h"
#include "signaling/xbox/account/xbox_sign_in_documents.h"

/** @brief Answer of PlayFab sign-in. */
typedef struct nethernet_playfab_login {
    char session_ticket[NETHERNET_XBOX_SECRET_LIMIT]; /**< Ticket exchanged for the Minecraft token. */
    char playfab_id[64];                              /**< PlayFab player ID. */
} nethernet_playfab_login;

/** @brief Answer of the Minecraft session service. */
typedef struct nethernet_minecraft_token {
    char authorization[NETHERNET_XBOX_SECRET_LIMIT]; /**< Value of the Authorization header, "MCToken ...". */
    int64_t valid_until;                             /**< Unix time of expiry. */
    char messaging_id[NETHERNET_UUID_TEXT_SIZE];     /**< Player messaging ID of the token, or empty without one. */
} nethernet_minecraft_token;

/** @brief Device described to the Minecraft session service. */
typedef struct nethernet_minecraft_device {
    const char *device_id;        /**< Random device identifier. */
    const char *game_version;     /**< Game version. */
    const char *playfab_title_id; /**< PlayFab title ID. */
} nethernet_minecraft_device;

/**
 * @brief Writes the body of PlayFab "LoginWithXbox".
 *
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_playfab_login_write(const char *title_id, const char *user_hash, const char *xsts_token, char *out,
                                     size_t capacity);

/**
 * @brief Reads the answer of PlayFab sign-in.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_playfab_login_read(const char *text, size_t size, nethernet_playfab_login *out);

/**
 * @brief Writes the body of "session/start".
 *
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_minecraft_session_write(const nethernet_minecraft_device *device, const char *session_ticket,
                                         char *out, size_t capacity);

/**
 * @brief Reads the answer of "session/start".
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_minecraft_token_read(const char *text, size_t size, nethernet_minecraft_token *out);

/**
 * @brief Writes the body of "multiplayer/session/start": the player key in base64 DER form.
 *
 * @return Size written, or zero when @p capacity is too small.
 */
size_t nethernet_multiplayer_token_request_write(const uint8_t *der_key, size_t der_size, char *out, size_t capacity);

/**
 * @brief Reads the signed token from the answer of "multiplayer/session/start".
 *
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_BUFFER_TOO_SMALL or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_multiplayer_token_read(const char *text, size_t size, char *out, size_t capacity);

#endif /* NETHERNET_SIGNALING_XBOX_ACCOUNT_XBOX_SERVICE_DOCUMENTS_H */
