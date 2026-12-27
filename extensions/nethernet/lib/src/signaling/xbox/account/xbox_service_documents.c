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
 * @file xbox_service_documents.c
 * @brief Bodies and answers of PlayFab sign-in and of the Minecraft session and multiplayer token services.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/account/xbox_service_documents.h"

#include <stdio.h>
#include <string.h>

#include "core/encoding/base64.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/rfc3339_time.h"
#include "core/json/json_reader.h"
#include "core/json/json_writer.h"
#include "security/jose/jws.h"
#include "web/http/http_message.h"

#define DOCUMENTS_KEY_CREATE_ACCOUNT       "CreateAccount"
#define DOCUMENTS_KEY_TITLE_ID             "TitleId"
#define DOCUMENTS_KEY_XBOX_TOKEN           "XboxToken"
#define DOCUMENTS_KEY_DATA                 "data"
#define DOCUMENTS_KEY_SESSION_TICKET       "SessionTicket"
#define DOCUMENTS_KEY_PLAY_FAB_ID          "PlayFabId"
#define DOCUMENTS_KEY_DEVICE               "device"
#define DOCUMENTS_KEY_APPLICATION_TYPE     "applicationType"
#define DOCUMENTS_VALUE_MINECRAFT_PE       "MinecraftPE"
#define DOCUMENTS_KEY_CAPABILITIES         "capabilities"
#define DOCUMENTS_VALUE_RAY_TRACING        "RayTracing"
#define DOCUMENTS_KEY_GAME_VERSION         "gameVersion"
#define DOCUMENTS_KEY_ID                   "id"
#define DOCUMENTS_KEY_MEMORY               "memory"
#define DOCUMENTS_KEY_PLATFORM             "platform"
#define DOCUMENTS_VALUE_WINDOWS10          "Windows10"
#define DOCUMENTS_VALUE_MEMORY             "17179869184"
#define DOCUMENTS_KEY_PLAY_FAB_TITLE_ID    "playFabTitleId"
#define DOCUMENTS_KEY_STORE_PLATFORM       "storePlatform"
#define DOCUMENTS_VALUE_UWP_STORE          "uwp.store"
#define DOCUMENTS_KEY_TYPE                 "type"
#define DOCUMENTS_KEY_USER                 "user"
#define DOCUMENTS_KEY_LANGUAGE             "language"
#define DOCUMENTS_VALUE_EN                 "en"
#define DOCUMENTS_KEY_LANGUAGE_CODE        "languageCode"
#define DOCUMENTS_VALUE_EN_US              "en-US"
#define DOCUMENTS_KEY_REGION_CODE          "regionCode"
#define DOCUMENTS_VALUE_US                 "US"
#define DOCUMENTS_KEY_TOKEN                "token"
#define DOCUMENTS_KEY_TOKEN_TYPE           "tokenType"
#define DOCUMENTS_VALUE_PLAY_FAB           "PlayFab"
#define DOCUMENTS_KEY_RESULT               "result"
#define DOCUMENTS_KEY_AUTHORIZATION_HEADER "authorizationHeader"
#define DOCUMENTS_KEY_VALID_UNTIL          "validUntil"
#define DOCUMENTS_KEY_PUBLIC_KEY           "publicKey"
#define DOCUMENTS_KEY_SIGNED_TOKEN         "signedToken"

/* Claim of the Minecraft service token that names the player in the messaging service. */
#define DOCUMENTS_CLAIM_MESSAGING_ID "pmid"

/* Largest claim set read from a service token. */
#define SERVICE_CLAIMS_LIMIT 6144U

enum { service_tokens = 1024, service_claim_tokens = 256 };

static size_t service_finish(nethernet_json_writer *writer)
{
    size_t size = 0;

    return nethernet_json_writer_finish(writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

size_t nethernet_playfab_login_write(const char *title_id, const char *user_hash, const char *xsts_token, char *out,
                                     const size_t capacity)
{
    char authorization[NETHERNET_XBOX_SECRET_LIMIT + 96];
    const int length =
        snprintf(authorization, sizeof(authorization), NETHERNET_XBOX_AUTHORIZATION_FORMAT, user_hash, xsts_token);

    if (!nethernet_format_fits(length, sizeof(authorization))) {
        return 0;
    }

    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_CREATE_ACCOUNT);
    nethernet_json_writer_boolean(&writer, true);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_TITLE_ID);
    nethernet_json_writer_string(&writer, title_id);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_XBOX_TOKEN);
    nethernet_json_writer_string(&writer, authorization);
    nethernet_json_writer_end_object(&writer);

    return service_finish(&writer);
}

nethernet_status nethernet_playfab_login_read(const char *text, const size_t size, nethernet_playfab_login *out)
{
    nethernet_json_token tokens[service_tokens];
    nethernet_json_document document;
    size_t length = 0;
    memset(out, 0, sizeof(*out));

    if (nethernet_json_parse(text, size, tokens, service_tokens, &document) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t data = nethernet_json_member(&document, 0, DOCUMENTS_KEY_DATA);

    if (!nethernet_json_string(&document, nethernet_json_member(&document, data, DOCUMENTS_KEY_SESSION_TICKET),
                               out->session_ticket, sizeof(out->session_ticket), &length) || length == 0 ||
        !nethernet_json_string(&document, nethernet_json_member(&document, data, DOCUMENTS_KEY_PLAY_FAB_ID),
                               out->playfab_id, sizeof(out->playfab_id), &length)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}

size_t nethernet_minecraft_session_write(const nethernet_minecraft_device *device, const char *session_ticket,
                                         char *out, const size_t capacity)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_DEVICE);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_APPLICATION_TYPE);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_MINECRAFT_PE);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_CAPABILITIES);
    nethernet_json_writer_begin_array(&writer);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_RAY_TRACING);
    nethernet_json_writer_end_array(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_GAME_VERSION);
    nethernet_json_writer_string(&writer, device->game_version);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_ID);
    nethernet_json_writer_string(&writer, device->device_id);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_MEMORY);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_MEMORY);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_PLATFORM);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_WINDOWS10);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_PLAY_FAB_TITLE_ID);
    nethernet_json_writer_string(&writer, device->playfab_title_id);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_STORE_PLATFORM);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_UWP_STORE);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_TYPE);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_WINDOWS10);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_USER);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_LANGUAGE);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_EN);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_LANGUAGE_CODE);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_EN_US);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_REGION_CODE);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_US);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_TOKEN);
    nethernet_json_writer_string(&writer, session_ticket);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_TOKEN_TYPE);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_PLAY_FAB);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_end_object(&writer);

    return service_finish(&writer);
}

/* Copies the player messaging ID claimed by the token of an authorization header; absent claims leave it empty. */
static void service_read_messaging_id(const char *authorization, const size_t size, char *out, const size_t capacity)
{
    nethernet_json_token tokens[service_claim_tokens];
    nethernet_json_document document;
    nethernet_jws_parts parts;
    char claims[SERVICE_CLAIMS_LIMIT + 1];
    size_t claims_size = 0;
    size_t length = 0;
    const char *space = memchr(authorization, ' ', size);
    const char *token = space != NULL ? space + 1 : authorization;
    const size_t token_size = size - (size_t)(token - authorization);
    out[0] = '\0';

    if (nethernet_jws_split(token, token_size, &parts) != NETHERNET_STATUS_OK ||
        !nethernet_jws_decode_payload(&parts, claims, sizeof(claims), &claims_size) ||
        nethernet_json_parse(claims, claims_size, tokens, service_claim_tokens, &document) != NETHERNET_STATUS_OK ||
        !nethernet_json_string(&document, nethernet_json_member(&document, 0, DOCUMENTS_CLAIM_MESSAGING_ID), out,
                               capacity, &length)) {
        out[0] = '\0';
    }
}

nethernet_status nethernet_minecraft_token_read(const char *text, const size_t size, nethernet_minecraft_token *out)
{
    nethernet_json_token tokens[service_tokens];
    nethernet_json_document document;
    char valid_until[64];
    size_t length = 0;
    memset(out, 0, sizeof(*out));

    if (nethernet_json_parse(text, size, tokens, service_tokens, &document) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t result = nethernet_json_member(&document, 0, DOCUMENTS_KEY_RESULT);

    if (!nethernet_json_string(&document, nethernet_json_member(&document, result, DOCUMENTS_KEY_AUTHORIZATION_HEADER),
                               out->authorization, sizeof(out->authorization), &length) || length == 0 ||
        !nethernet_http_is_field_value((nethernet_text_view){.data = out->authorization, .size = length}) ||
        !nethernet_json_string(&document, nethernet_json_member(&document, result, DOCUMENTS_KEY_VALID_UNTIL),
                               valid_until, sizeof(valid_until), &length) ||
        !nethernet_rfc3339_time_parse(valid_until, length, &out->valid_until)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    service_read_messaging_id(out->authorization, NETHERNET_ARRAY_TEXT_LENGTH(out->authorization), out->messaging_id,
                              sizeof(out->messaging_id));

    return NETHERNET_STATUS_OK;
}

size_t nethernet_multiplayer_token_request_write(const uint8_t *der_key, const size_t der_size, char *out,
                                                 const size_t capacity)
{
    char encoded[256];
    const size_t encoded_size = nethernet_base64_encode(der_key, der_size, NETHERNET_BASE64_STANDARD, encoded,
                                                        sizeof(encoded));
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_PUBLIC_KEY);
    nethernet_json_writer_string_bytes(&writer, encoded, encoded_size);
    nethernet_json_writer_end_object(&writer);

    return service_finish(&writer);
}

nethernet_status nethernet_multiplayer_token_read(const char *text, const size_t size, char *out, const size_t capacity)
{
    nethernet_json_token tokens[service_tokens];
    nethernet_json_document document;
    size_t length = 0;

    if (nethernet_json_parse(text, size, tokens, service_tokens, &document) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t token = nethernet_json_member(&document, nethernet_json_member(&document, 0, DOCUMENTS_KEY_RESULT),
                                               DOCUMENTS_KEY_SIGNED_TOKEN);

    if (nethernet_json_type_of(&document, token) != NETHERNET_JSON_STRING) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (!nethernet_json_string(&document, token, out, capacity, &length)) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    return length > 0 ? NETHERNET_STATUS_OK : NETHERNET_STATUS_MALFORMED;
}
