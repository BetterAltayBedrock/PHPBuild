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
 * @file xbox_sign_in_documents.c
 * @brief Bodies and answers of the sign-in chain: Microsoft account, Xbox Live device, SISU and XSTS tokens.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/account/xbox_sign_in_documents.h"

#include <string.h>

#include "core/encoding/base64.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/rfc3339_time.h"
#include "core/json/json_reader.h"
#include "core/json/json_writer.h"
#include "security/jose/jose_names.h"
#include "web/http/http_message.h"
#include "web/http/http_url.h"

#define DOCUMENTS_RELYING_DEVICE NETHERNET_URL_PREFIX_HTTP "auth.xboxlive.com"
#define DOCUMENTS_RELYING_XBOX   NETHERNET_URL_PREFIX_HTTP "xboxlive.com"

#define DOCUMENTS_KEY_DEVICE_CODE              "device_code"
#define DOCUMENTS_KEY_USER_CODE                "user_code"
#define DOCUMENTS_KEY_VERIFICATION_URI         "verification_uri"
#define DOCUMENTS_KEY_EXPIRES_IN               "expires_in"
#define DOCUMENTS_KEY_INTERVAL                 "interval"
#define DOCUMENTS_KEY_ERROR                    "error"
#define DOCUMENTS_KEY_ACCESS_TOKEN             "access_token"
#define DOCUMENTS_KEY_REFRESH_TOKEN            "refresh_token"
#define DOCUMENTS_KEY_TOKEN                    "Token"
#define DOCUMENTS_KEY_NOT_AFTER                "NotAfter"
#define DOCUMENTS_KEY_DISPLAY_CLAIMS           "DisplayClaims"
#define DOCUMENTS_KEY_XUI                      "xui"
#define DOCUMENTS_KEY_UHS                      "uhs"
#define DOCUMENTS_KEY_XID                      "xid"
#define DOCUMENTS_KEY_GTG                      "gtg"
#define DOCUMENTS_KEY_USER_TOKEN               "UserToken"
#define DOCUMENTS_KEY_TITLE_TOKEN              "TitleToken"
#define DOCUMENTS_KEY_AUTHORIZATION_TOKEN      "AuthorizationToken"
#define DOCUMENTS_KEY_USE                      "use"
#define DOCUMENTS_VALUE_SIG                    "sig"
#define DOCUMENTS_KEY_PROPERTIES               "Properties"
#define DOCUMENTS_KEY_AUTH_METHOD              "AuthMethod"
#define DOCUMENTS_VALUE_PROOF_OF_POSSESSION    "ProofOfPossession"
#define DOCUMENTS_KEY_DEVICE_TYPE              "DeviceType"
#define DOCUMENTS_KEY_ID                       "Id"
#define DOCUMENTS_KEY_PROOF_KEY                "ProofKey"
#define DOCUMENTS_KEY_VERSION                  "Version"
#define DOCUMENTS_KEY_RELYING_PARTY            "RelyingParty"
#define DOCUMENTS_KEY_TOKEN_TYPE               "TokenType"
#define DOCUMENTS_KEY_ACCESS_TOKEN_2           "AccessToken"
#define DOCUMENTS_LINE_T                       "t="
#define DOCUMENTS_KEY_APP_ID                   "AppId"
#define DOCUMENTS_KEY_DEVICE_TOKEN             "DeviceToken"
#define DOCUMENTS_KEY_SANDBOX                  "Sandbox"
#define DOCUMENTS_VALUE_RETAIL                 "RETAIL"
#define DOCUMENTS_KEY_SITE_NAME                "SiteName"
#define DOCUMENTS_VALUE_USER_AUTH_XBOXLIVE_COM "user.auth.xboxlive.com"
#define DOCUMENTS_KEY_USE_MODERN_GAMERTAG      "UseModernGamertag"
#define DOCUMENTS_KEY_SANDBOX_ID               "SandboxId"
#define DOCUMENTS_KEY_USER_TOKENS              "UserTokens"

enum { document_tokens = 512 };

static bool documents_text(const nethernet_json_document *document, const size_t object, const char *name, char *out,
                           const size_t capacity)
{
    size_t size = 0;
    out[0] = '\0';

    return nethernet_json_string(document, nethernet_json_member(document, object, name), out, capacity, &size);
}

/* Reads a text that becomes part of a header line: a line end in it would let one service write into the requests sent
 * to another. */
static bool documents_header_text(const nethernet_json_document *document, const size_t object, const char *name,
                                  char *out, const size_t capacity)
{
    size_t size = 0;
    out[0] = '\0';

    return nethernet_json_string(document, nethernet_json_member(document, object, name), out, capacity, &size) &&
           nethernet_http_is_field_value((nethernet_text_view){.data = out, .size = size});
}

static bool documents_integer(const nethernet_json_document *document, const size_t object, const char *name,
                              int64_t *out)
{
    return nethernet_json_integer(document, nethernet_json_member(document, object, name), out);
}

nethernet_status nethernet_live_device_code_read(const char *text, const size_t size, nethernet_live_device_code *out)
{
    nethernet_json_token tokens[document_tokens];
    nethernet_json_document document;
    memset(out, 0, sizeof(*out));
    out->interval_s = NETHERNET_LIVE_POLL_INTERVAL_S;

    if (nethernet_json_parse(text, size, tokens, document_tokens, &document) != NETHERNET_STATUS_OK ||
        !documents_text(&document, 0, DOCUMENTS_KEY_DEVICE_CODE, out->device_code, sizeof(out->device_code)) ||
        !documents_text(&document, 0, DOCUMENTS_KEY_USER_CODE, out->user_code, sizeof(out->user_code)) ||
        !documents_text(&document, 0, DOCUMENTS_KEY_VERIFICATION_URI, out->verification_uri,
                        sizeof(out->verification_uri)) ||
        !documents_integer(&document, 0, DOCUMENTS_KEY_EXPIRES_IN, &out->expires_in_s)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    (void)documents_integer(&document, 0, DOCUMENTS_KEY_INTERVAL, &out->interval_s);
    out->interval_s = out->interval_s > 0 ? out->interval_s : NETHERNET_LIVE_POLL_INTERVAL_S;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_live_token_read(const char *text, const size_t size, nethernet_live_token *out)
{
    nethernet_json_token tokens[document_tokens];
    nethernet_json_document document;
    memset(out, 0, sizeof(*out));

    if (nethernet_json_parse(text, size, tokens, document_tokens, &document) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (documents_text(&document, 0, DOCUMENTS_KEY_ERROR, out->error, sizeof(out->error))) {
        return NETHERNET_STATUS_OK;
    }

    if (!documents_text(&document, 0, DOCUMENTS_KEY_ACCESS_TOKEN, out->access_token, sizeof(out->access_token)) ||
        !documents_integer(&document, 0, DOCUMENTS_KEY_EXPIRES_IN, &out->expires_in_s) ||
        out->access_token[0] == '\0') {
        return NETHERNET_STATUS_MALFORMED;
    }

    (void)documents_text(&document, 0, DOCUMENTS_KEY_REFRESH_TOKEN, out->refresh_token, sizeof(out->refresh_token));

    return NETHERNET_STATUS_OK;
}

static nethernet_status documents_read_token(const nethernet_json_document *document, const size_t object,
                                             nethernet_xbox_token *out)
{
    char not_after[64];
    memset(out, 0, sizeof(*out));

    if (!documents_header_text(document, object, DOCUMENTS_KEY_TOKEN, out->token, sizeof(out->token)) ||
        out->token[0] == '\0' ||
        !documents_text(document, object, DOCUMENTS_KEY_NOT_AFTER, not_after, sizeof(not_after)) ||
        !nethernet_rfc3339_time_parse(not_after, nethernet_bounded_length(not_after, NETHERNET_TEXT_LIMIT),
                                      &out->not_after)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t claims = nethernet_json_member(document, object, DOCUMENTS_KEY_DISPLAY_CLAIMS);
    const size_t user = nethernet_json_element(document, nethernet_json_member(document, claims, DOCUMENTS_KEY_XUI), 0);

    if (user != SIZE_MAX) {
        if (!documents_header_text(document, user, DOCUMENTS_KEY_UHS, out->user_hash, sizeof(out->user_hash)) &&
            out->user_hash[0] != '\0') {
            return NETHERNET_STATUS_MALFORMED;
        }

        (void)documents_text(document, user, DOCUMENTS_KEY_XID, out->xuid, sizeof(out->xuid));
        (void)documents_text(document, user, DOCUMENTS_KEY_GTG, out->gamertag, sizeof(out->gamertag));
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_xbox_token_read(const char *text, const size_t size, nethernet_xbox_token *out)
{
    nethernet_json_token tokens[document_tokens];
    nethernet_json_document document;

    if (nethernet_json_parse(text, size, tokens, document_tokens, &document) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return documents_read_token(&document, 0, out);
}

nethernet_status nethernet_sisu_tokens_read(const char *text, const size_t size, nethernet_sisu_tokens *out)
{
    nethernet_json_token tokens[document_tokens];
    nethernet_json_document document;

    if (nethernet_json_parse(text, size, tokens, document_tokens, &document) != NETHERNET_STATUS_OK ||
        documents_read_token(&document, nethernet_json_member(&document, 0, DOCUMENTS_KEY_USER_TOKEN), &out->user) !=
            NETHERNET_STATUS_OK ||
        documents_read_token(&document, nethernet_json_member(&document, 0, DOCUMENTS_KEY_TITLE_TOKEN), &out->title) !=
            NETHERNET_STATUS_OK ||
        documents_read_token(&document, nethernet_json_member(&document, 0, DOCUMENTS_KEY_AUTHORIZATION_TOKEN),
                             &out->authorization) != NETHERNET_STATUS_OK ||
        out->authorization.user_hash[0] == '\0') {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}

static void documents_coordinate(nethernet_json_writer *writer, const uint8_t *coordinate)
{
    char text[64];
    const size_t size = nethernet_base64_encode(coordinate, NETHERNET_EC_P256_COORDINATE_SIZE, NETHERNET_BASE64_URL,
                                                text, sizeof(text));
    nethernet_json_writer_string_bytes(writer, text, size);
}

static void documents_proof_key(nethernet_json_writer *writer, const nethernet_proof_key *key)
{
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_ALG);
    nethernet_json_writer_string(writer, NETHERNET_JOSE_VALUE_ES256);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_CRV);
    nethernet_json_writer_string(writer, NETHERNET_JOSE_VALUE_P_256);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_KTY);
    nethernet_json_writer_string(writer, NETHERNET_JOSE_VALUE_EC);
    nethernet_json_writer_key(writer, DOCUMENTS_KEY_USE);
    nethernet_json_writer_string(writer, DOCUMENTS_VALUE_SIG);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_X);
    documents_coordinate(writer, key->point.x);
    nethernet_json_writer_key(writer, NETHERNET_JOSE_KEY_Y);
    documents_coordinate(writer, key->point.y);
    nethernet_json_writer_end_object(writer);
}

static size_t documents_finish(nethernet_json_writer *writer)
{
    size_t size = 0;

    return nethernet_json_writer_finish(writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

size_t nethernet_xbox_device_request_write(const nethernet_xbox_device *device, const nethernet_proof_key *key,
                                           char *out, const size_t capacity)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_PROPERTIES);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_AUTH_METHOD);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_PROOF_OF_POSSESSION);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_DEVICE_TYPE);
    nethernet_json_writer_string(&writer, device->device_type);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_ID);
    nethernet_json_writer_string(&writer, device->device_id);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_PROOF_KEY);
    documents_proof_key(&writer, key);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_VERSION);
    nethernet_json_writer_string(&writer, device->device_version);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_RELYING_PARTY);
    nethernet_json_writer_string(&writer, DOCUMENTS_RELYING_DEVICE);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_TOKEN_TYPE);
    nethernet_json_writer_string(&writer, NETHERNET_JOSE_VALUE_JWT);
    nethernet_json_writer_end_object(&writer);

    return documents_finish(&writer);
}

size_t nethernet_sisu_request_write(const nethernet_xbox_device *device, const nethernet_proof_key *key,
                                    const char *access_token, const char *device_token, char *out,
                                    const size_t capacity)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_ACCESS_TOKEN_2);
    char prefixed[NETHERNET_XBOX_SECRET_LIMIT + 2];
    const size_t access_size = nethernet_bounded_length(access_token, NETHERNET_TEXT_LIMIT);

    if (access_size + 3 > sizeof(prefixed)) {
        return 0;
    }

    memcpy(prefixed, DOCUMENTS_LINE_T, 2);
    memcpy(prefixed + 2, access_token, access_size + 1);
    nethernet_json_writer_string(&writer, prefixed);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_APP_ID);
    nethernet_json_writer_string(&writer, device->client_id);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_DEVICE_TOKEN);
    nethernet_json_writer_string(&writer, device_token);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_PROOF_KEY);
    documents_proof_key(&writer, key);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_RELYING_PARTY);
    nethernet_json_writer_string(&writer, DOCUMENTS_RELYING_XBOX);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_SANDBOX);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_RETAIL);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_SITE_NAME);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_USER_AUTH_XBOXLIVE_COM);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_USE_MODERN_GAMERTAG);
    nethernet_json_writer_boolean(&writer, true);
    nethernet_json_writer_end_object(&writer);

    return documents_finish(&writer);
}

size_t nethernet_xsts_request_write(const char *relying_party, const char *device_token, const char *title_token,
                                    const char *user_token, char *out, const size_t capacity)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_PROPERTIES);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_DEVICE_TOKEN);
    nethernet_json_writer_string(&writer, device_token);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_SANDBOX_ID);
    nethernet_json_writer_string(&writer, DOCUMENTS_VALUE_RETAIL);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_TITLE_TOKEN);
    nethernet_json_writer_string(&writer, title_token);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_USER_TOKENS);
    nethernet_json_writer_begin_array(&writer);
    nethernet_json_writer_string(&writer, user_token);
    nethernet_json_writer_end_array(&writer);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_RELYING_PARTY);
    nethernet_json_writer_string(&writer, relying_party);
    nethernet_json_writer_key(&writer, DOCUMENTS_KEY_TOKEN_TYPE);
    nethernet_json_writer_string(&writer, NETHERNET_JOSE_VALUE_JWT);
    nethernet_json_writer_end_object(&writer);

    return documents_finish(&writer);
}
