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
 * @file xbox_multiplayer_token.c
 * @brief Request of a multiplayer token: the authentication service signs a player key for one session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/service/xbox_multiplayer_token.h"

#include <stdio.h>

#include "core/memory/allocation.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/public_key_info.h"
#include "security/crypto/secure_zero.h"
#include "web/http/http_names.h"

/* Header lines of the token request. */
#define TOKEN_REQUEST_HEADERS NETHERNET_HTTP_ACCEPT_JSON NETHERNET_HTTP_AUTHORIZATION_FORMAT
#define TOKEN_REQUEST_PATH    "%s/api/v1.0/multiplayer/session/start"

struct nethernet_multiplayer_token_request {
    nethernet_xbox_account *account;
    nethernet_multiplayer_token_handler handler;
    void *context;
    nethernet_http_fetch *fetch;
    char token[NETHERNET_XBOX_SECRET_LIMIT];
};

static void token_request_free(nethernet_multiplayer_token_request *request)
{
    nethernet_xbox_account *account = request->account;
    nethernet_secure_zero(request, sizeof(*request));
    nethernet_release(account->allocator, request, sizeof(*request));
    nethernet_xbox_account_release(account);
}

static void token_on_response(void *context, nethernet_status status, const nethernet_http_message *response)
{
    nethernet_multiplayer_token_request *request = context;
    request->fetch = NULL;

    if (status == NETHERNET_STATUS_OK) {
        status = response->status != NETHERNET_HTTP_OK
                     ? NETHERNET_STATUS_AUTH_FAILED
                     : nethernet_multiplayer_token_read((const char *)response->body, response->body_size,
                                                        request->token, sizeof(request->token));
    }

    request->handler(request->context, status, status == NETHERNET_STATUS_OK ? request->token : NULL);
    token_request_free(request);
}

nethernet_status nethernet_multiplayer_token_request_start(nethernet_xbox_account *account,
                                                           const nethernet_ec_public_point *key,
                                                           const nethernet_multiplayer_token_handler handler,
                                                           void *context,
                                                           nethernet_multiplayer_token_request **out_request)
{
    *out_request = NULL;

    if (!nethernet_xbox_account_is_ready(account)) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    nethernet_multiplayer_token_request *request =
        nethernet_allocate_zeroed(account->allocator, sizeof(*request), _Alignof(nethernet_multiplayer_token_request));

    if (request == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    uint8_t der[NETHERNET_PUBLIC_KEY_INFO_LIMIT];
    char body[512];
    char url[NETHERNET_XBOX_URL_LIMIT + 64];
    char headers[NETHERNET_XBOX_SECRET_LIMIT + 64];
    const size_t der_size = nethernet_public_key_info_write(key, der, sizeof(der));
    const size_t body_size = nethernet_multiplayer_token_request_write(der, der_size, body, sizeof(body));
    const bool formatted =
        nethernet_format_fits(snprintf(url, sizeof(url), TOKEN_REQUEST_PATH, account->auth_service), sizeof(url)) &&
        nethernet_format_fits(snprintf(headers, sizeof(headers), TOKEN_REQUEST_HEADERS,
                                       account->minecraft.authorization), sizeof(headers));
    request->account = account;
    request->handler = handler;
    request->context = context;
    nethernet_xbox_account_retain(account);
    const nethernet_http_fetch_setup setup = {
        .url = url,
        .method = NETHERNET_HTTP_METHOD_POST,
        .content_type = NETHERNET_HTTP_MEDIA_JSON,
        .body = body,
        .body_size = body_size,
        .headers = headers,
        .tls = account->tls,
        .response_limit = NETHERNET_XBOX_RESPONSE_LIMIT,
        .timeout_ms = account->request_timeout_ms,
    };
    nethernet_status status = NETHERNET_STATUS_INVALID_ARGUMENT;

    if (body_size > 0 && formatted) {
        status = nethernet_http_fetch_start(nethernet_runtime_name_resolver(account->runtime), account->worker,
                                            account->allocator, &setup, token_on_response, request, &request->fetch);
    }

    nethernet_secure_zero(headers, sizeof(headers));

    if (status != NETHERNET_STATUS_OK) {
        token_request_free(request);

        return status;
    }

    *out_request = request;

    return NETHERNET_STATUS_OK;
}

void nethernet_multiplayer_token_request_cancel(nethernet_multiplayer_token_request *request)
{
    if (request->fetch != NULL) {
        nethernet_http_fetch_cancel(request->fetch);
    }

    token_request_free(request);
}
