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
 * @file xbox_account_chain.c
 * @brief Sign-in chain of an Xbox account: Microsoft account, device, SISU, XSTS, PlayFab and Minecraft tokens.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/log/log_categories.h"
#include "core/log/log_fields.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/secure_zero.h"
#include "signaling/authorization/discovery_document.h"
#include "signaling/xbox/account/xbox_account_record.h"
#include "signaling/xbox/account/xbox_clock.h"
#include "signaling/xbox/account/xbox_signature.h"
#include "web/http/http_form.h"
#include "web/http/http_names.h"
#include "web/http/http_url.h"

/* Place of the title ID in the address of the PlayFab service. */
#define CHAIN_TITLE_MARKER "{title}"

#define CHAIN_SCOPE             "service::user.auth.xboxlive.com::MBI_SSL"
#define CHAIN_DEVICE_CODE_GRANT "urn:ietf:params:oauth:grant-type:device_code"

/* Form fields and values of the device code flow (RFC 8628). */
#define CHAIN_FIELD_CLIENT_ID     "client_id"
#define CHAIN_FIELD_SCOPE         "scope"
#define CHAIN_FIELD_RESPONSE_TYPE "response_type"
#define CHAIN_FIELD_DEVICE_CODE   "device_code"
#define CHAIN_FIELD_GRANT_TYPE    "grant_type"
#define CHAIN_FIELD_REFRESH_TOKEN "refresh_token"
#define CHAIN_VALUE_DEVICE_CODE   "device_code"
#define CHAIN_VALUE_REFRESH_TOKEN "refresh_token"

/* Error codes of the token endpoint: the first three while the user has not finished, the last when a refresh token is
 * expired or revoked. */
#define CHAIN_ERROR_PENDING       "authorization_pending"
#define CHAIN_ERROR_SLOW_DOWN     "slow_down"
#define CHAIN_ERROR_EXPIRED       "expired_token"
#define CHAIN_ERROR_INVALID_GRANT "invalid_grant"

/* Requests of the PlayFab and Minecraft services. */
#define CHAIN_PATH_LOGIN         "/Client/LoginWithXbox"
#define CHAIN_PATH_SESSION_START "/api/v1.0/session/start"

/* Relying party of the token PlayFab takes. */
#define CHAIN_PLAYFAB_RELYING NETHERNET_URL_PREFIX_HTTP "playfab.xboxlive.com/"

/* Header lines of a signed token request. */
#define CHAIN_SIGNED_HEADERS NETHERNET_XBOX_CONTRACT_HEADER "1" NETHERNET_HTTP_LINE_END NETHERNET_XBOX_SIGNATURE_FORMAT

/* Bounds of the wait before the tokens are renewed, whatever validity they state. */
#define CHAIN_RENEW_FLOOR_S   60
#define CHAIN_RENEW_CEILING_S 86400

static bool chain_valid(const nethernet_xbox_account *account, const int64_t not_after)
{
    return not_after - NETHERNET_XBOX_RENEW_MARGIN_S > nethernet_xbox_clock_now_s(&account->clock);
}

static void chain_log(const nethernet_xbox_account *account, const nethernet_log_level level, const char *text,
                      const nethernet_status status)
{
    const nethernet_log_field fields[] = {NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status))};

    nethernet_log_write(nethernet_runtime_log_category(account->runtime, NETHERNET_LOG_XBOX),
                        level, NETHERNET_LOG_TEXT_STRING(text), fields, status != NETHERNET_STATUS_OK ? 1U : 0);
}

static void chain_schedule(nethernet_xbox_account *account, const uint32_t delay_ms)
{
    nethernet_timer_wheel *timers = nethernet_worker_timers(account->worker);
    nethernet_timer_wheel_cancel(timers, &account->timer);
    nethernet_timer_wheel_arm(timers, &account->timer, nethernet_monotonic_clock_now_ms() + delay_ms);
}

static void chain_report(nethernet_xbox_account *account, const nethernet_status status)
{
    if (account->reported) {
        return;
    }

    account->reported = true;
    const nethernet_xbox_profile profile = {
        .xuid = account->sisu.authorization.xuid,
        .gamertag = account->sisu.authorization.gamertag,
        .user_hash = account->sisu.authorization.user_hash,
    };

    if (status == NETHERNET_STATUS_OK) {
        NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(account->runtime, NETHERNET_LOG_XBOX),
                             NETHERNET_LOG_LEVEL_INFO, "signed in to Xbox",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_GAMERTAG, profile.gamertag),
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_XUID, profile.xuid));
    } else {
        chain_log(account, NETHERNET_LOG_LEVEL_ERROR, "Xbox sign-in failed", status);
    }

    if (account->events.on_ready != NULL) {
        account->events.on_ready(account, status, status == NETHERNET_STATUS_OK ? &profile : NULL,
                                 account->events.user);
    }
}

/* A failure before the first sign-in ends it; afterwards the chain retries from the token refresh. */
static void chain_fail(nethernet_xbox_account *account, const nethernet_status status)
{
    chain_log(account, NETHERNET_LOG_LEVEL_WARNING, "sign-in step failed", status);
    account->stage = NETHERNET_XBOX_STAGE_IDLE;

    if (!account->ready) {
        chain_report(account, status);

        return;
    }

    chain_schedule(account, account->retry_ms);
    account->retry_ms =
        account->retry_ms >= NETHERNET_XBOX_RETRY_MAX_MS / 2 ? NETHERNET_XBOX_RETRY_MAX_MS : account->retry_ms * 2;
}

static void chain_retry_later(nethernet_xbox_account *account, const nethernet_status status)
{
    chain_log(account, NETHERNET_LOG_LEVEL_INFO, "sign-in step will be retried", status);
    chain_schedule(account, account->retry_ms);
    account->retry_ms =
        account->retry_ms >= NETHERNET_XBOX_RETRY_MAX_MS / 2 ? NETHERNET_XBOX_RETRY_MAX_MS : account->retry_ms * 2;
}

static void chain_on_response(void *context, nethernet_status status, const nethernet_http_message *response);

/* Request of one step of the chain. */
typedef struct chain_request {
    const char *url;          /* Absolute URL. */
    const char *method;       /* Method. */
    const char *content_type; /* Content type of the body, or null without body. */
    const char *body;         /* Body, or null. */
    size_t body_size;         /* Body size. */
    const char *headers;      /* Further header lines, or null. */
} chain_request;

static bool chain_send(nethernet_xbox_account *account, const nethernet_xbox_stage stage, const chain_request *request)
{
    const nethernet_http_fetch_setup setup = {
        .url = request->url,
        .method = request->method,
        .content_type = request->content_type,
        .body = request->body,
        .body_size = request->body_size,
        .headers = request->headers,
        .tls = account->tls,
        .response_limit = NETHERNET_XBOX_RESPONSE_LIMIT,
        .timeout_ms = account->request_timeout_ms,
    };
    account->stage = stage;

    return nethernet_http_fetch_start(nethernet_runtime_name_resolver(account->runtime), account->worker,
                                      account->allocator, &setup, chain_on_response, account, &account->fetch) ==
           NETHERNET_STATUS_OK;
}

/* Xbox Live token requests carry a Signature header computed over the request. */
static bool chain_send_signed(nethernet_xbox_account *account, const nethernet_xbox_stage stage, const char *url,
                              const char *body, const size_t body_size)
{
    char signature[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE];
    char headers[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE + 96];

    if (nethernet_xbox_account_sign(account, NETHERNET_HTTP_METHOD_POST, url, NULL, body, body_size, signature) !=
            NETHERNET_STATUS_OK ||
        !nethernet_format_fits(snprintf(headers, sizeof(headers), CHAIN_SIGNED_HEADERS, signature), sizeof(headers))) {
        return false;
    }

    return chain_send(account, stage,
                      &(chain_request){
                          .url = url,
                          .method = NETHERNET_HTTP_METHOD_POST,
                          .content_type = NETHERNET_HTTP_MEDIA_JSON,
                          .body = body,
                          .body_size = body_size,
                          .headers = headers,
                      });
}

static bool chain_form(nethernet_xbox_account *account, const nethernet_xbox_stage stage, const char *url,
                       const char *const *fields, const size_t count)
{
    char *body = account->scratch;
    nethernet_text_builder builder;
    nethernet_text_builder_init(&builder, body, sizeof(account->scratch));

    for (size_t index = 0; index + 1 < count; index += 2) {
        nethernet_http_form_append(&builder, fields[index], fields[index + 1]);
    }

    return nethernet_text_builder_finish(&builder) && chain_send(account, stage,
                                                                 &(chain_request){
                                                                     .url = url,
                                                                     .method = NETHERNET_HTTP_METHOD_POST,
                                                                     .content_type = NETHERNET_HTTP_MEDIA_FORM,
                                                                     .body = body,
                                                                     .body_size = builder.size,
                                                                     .headers = NULL,
                                                                 });
}

static void chain_step(nethernet_xbox_account *account, nethernet_xbox_stage stage);

static void chain_request_device_code(nethernet_xbox_account *account)
{
    const char *fields[] = {
        CHAIN_FIELD_CLIENT_ID, account->client_id,        CHAIN_FIELD_SCOPE,
        CHAIN_SCOPE,           CHAIN_FIELD_RESPONSE_TYPE, CHAIN_VALUE_DEVICE_CODE,
    };

    if (!chain_form(account, NETHERNET_XBOX_STAGE_DEVICE_CODE, account->addresses.live_device_code, fields, 6)) {
        chain_fail(account, NETHERNET_STATUS_OUT_OF_MEMORY);
    }
}

static void chain_poll(nethernet_xbox_account *account)
{
    if (nethernet_xbox_clock_now_s(&account->clock) >= account->device_code_expires) {
        chain_fail(account, NETHERNET_STATUS_TIMED_OUT);

        return;
    }

    const char *fields[] = {
        CHAIN_FIELD_GRANT_TYPE, CHAIN_DEVICE_CODE_GRANT, CHAIN_FIELD_CLIENT_ID,
        account->client_id,     CHAIN_FIELD_DEVICE_CODE, account->device_code.device_code,
    };

    if (!chain_form(account, NETHERNET_XBOX_STAGE_POLL, account->addresses.live_token, fields, 6)) {
        chain_fail(account, NETHERNET_STATUS_OUT_OF_MEMORY);
    }
}

static void chain_refresh(nethernet_xbox_account *account)
{
    const char *fields[] = {
        CHAIN_FIELD_CLIENT_ID,     account->client_id,          CHAIN_FIELD_GRANT_TYPE, CHAIN_VALUE_REFRESH_TOKEN,
        CHAIN_FIELD_REFRESH_TOKEN, account->live.refresh_token, CHAIN_FIELD_SCOPE,      CHAIN_SCOPE,
    };

    if (!chain_form(account, NETHERNET_XBOX_STAGE_REFRESH, account->addresses.live_token, fields, 8)) {
        chain_fail(account, NETHERNET_STATUS_OUT_OF_MEMORY);
    }
}

static nethernet_xbox_device chain_device(const nethernet_xbox_account *account)
{
    return (nethernet_xbox_device){
        .client_id = account->client_id,
        .device_type = account->device_type,
        .device_version = account->device_version,
        .device_id = account->device_id,
    };
}

static void chain_signed_step(nethernet_xbox_account *account, const nethernet_xbox_stage stage)
{
    char *body = account->scratch;
    const size_t capacity = sizeof(account->scratch);
    const nethernet_xbox_device device = chain_device(account);
    size_t size;
    const char *url;

    if (stage == NETHERNET_XBOX_STAGE_DEVICE_TOKEN) {
        size = nethernet_xbox_device_request_write(&device, &account->proof_key, body, capacity);
        url = account->addresses.device_authenticate;
    } else if (stage == NETHERNET_XBOX_STAGE_SISU) {
        size = nethernet_sisu_request_write(&device, &account->proof_key, account->live.access_token,
                                            account->device_token.token, body, capacity);
        url = account->addresses.sisu_authorize;
    } else {
        size = nethernet_xsts_request_write(CHAIN_PLAYFAB_RELYING, account->device_token.token,
                                            account->sisu.title.token, account->sisu.user.token, body, capacity);
        url = account->addresses.xsts_authorize;
    }

    if (size == 0 || !chain_send_signed(account, stage, url, body, size)) {
        chain_fail(account, NETHERNET_STATUS_OUT_OF_MEMORY);
    }
}

static void chain_playfab(nethernet_xbox_account *account)
{
    char *body = account->scratch;
    char url[NETHERNET_XBOX_URL_LIMIT + 64];
    char title[32];
    const char *base = account->addresses.playfab;
    const char *marker = strstr(base, CHAIN_TITLE_MARKER);
    const size_t length = NETHERNET_ARRAY_TEXT_LENGTH(account->playfab_title_id);

    for (size_t index = 0; index <= length && index < sizeof(title); ++index) {
        char character = account->playfab_title_id[index];

        if (character >= 'A' && character <= 'Z') {
            character = (char)(character - 'A' + 'a');
        }

        title[index] = character;
    }

    const int written = marker != NULL
                            ? snprintf(url, sizeof(url), "%.*s%s%s" CHAIN_PATH_LOGIN, (int)(marker - base), base,
                                       title, marker + NETHERNET_LITERAL_LENGTH(CHAIN_TITLE_MARKER))
                            : snprintf(url, sizeof(url), "%s" CHAIN_PATH_LOGIN, base);
    const size_t size = nethernet_playfab_login_write(account->playfab_title_id, account->playfab_xsts.user_hash,
                                                      account->playfab_xsts.token, body, sizeof(account->scratch));

    if (!nethernet_format_fits(written, sizeof(url)) || size == 0 ||
        !chain_send(account, NETHERNET_XBOX_STAGE_PLAYFAB,
                    &(chain_request){
                        .url = url,
                        .method = NETHERNET_HTTP_METHOD_POST,
                        .content_type = NETHERNET_HTTP_MEDIA_JSON,
                        .body = body,
                        .body_size = size,
                        .headers = NULL,
                    })) {
        chain_fail(account, NETHERNET_STATUS_OUT_OF_MEMORY);
    }
}

static void chain_minecraft(nethernet_xbox_account *account)
{
    char *body = account->scratch;
    char url[NETHERNET_XBOX_URL_LIMIT + 64];
    const nethernet_minecraft_device device = {
        .device_id = account->session_device_id,
        .game_version = account->game_version,
        .playfab_title_id = account->playfab_title_id,
    };
    const size_t size =
        nethernet_minecraft_session_write(&device, account->playfab.session_ticket, body, sizeof(account->scratch));
    const int written = snprintf(url, sizeof(url), "%s" CHAIN_PATH_SESSION_START, account->auth_service);

    if (!nethernet_format_fits(written, sizeof(url)) || size == 0 ||
        !chain_send(account, NETHERNET_XBOX_STAGE_MINECRAFT,
                    &(chain_request){
                        .url = url,
                        .method = NETHERNET_HTTP_METHOD_POST,
                        .content_type = NETHERNET_HTTP_MEDIA_JSON,
                        .body = body,
                        .body_size = size,
                        .headers = NETHERNET_HTTP_ACCEPT_JSON,
                    })) {
        chain_fail(account, NETHERNET_STATUS_OUT_OF_MEMORY);
    }
}

static int64_t chain_earliest_expiry(const nethernet_xbox_account *account)
{
    int64_t earliest = account->minecraft.valid_until;
    const int64_t others[] = {
        account->sisu.authorization.not_after,
        account->sisu.user.not_after,
        account->playfab_xsts.not_after,
    };

    for (size_t index = 0; index < sizeof(others) / sizeof(others[0]); ++index) {
        earliest = others[index] < earliest ? others[index] : earliest;
    }

    return earliest;
}

static void chain_signed_in(nethernet_xbox_account *account)
{
    if (!nethernet_format_fits(snprintf(account->xbox_authorization, sizeof(account->xbox_authorization),
                                        NETHERNET_XBOX_AUTHORIZATION_FORMAT, account->sisu.authorization.user_hash,
                                        account->sisu.authorization.token), sizeof(account->xbox_authorization))) {
        chain_fail(account, NETHERNET_STATUS_AUTH_FAILED);

        return;
    }

    account->stage = NETHERNET_XBOX_STAGE_IDLE;
    account->ready = true;
    account->retry_ms = NETHERNET_XBOX_RETRY_MIN_MS;
    int64_t delay_s =
        chain_earliest_expiry(account) - NETHERNET_XBOX_RENEW_MARGIN_S - nethernet_xbox_clock_now_s(&account->clock);

    if (delay_s < CHAIN_RENEW_FLOOR_S) {
        delay_s = CHAIN_RENEW_FLOOR_S;
    } else if (delay_s > CHAIN_RENEW_CEILING_S) {
        delay_s = CHAIN_RENEW_CEILING_S;
    }

    chain_schedule(account, (uint32_t)(delay_s * 1000));

    for (const nethernet_xbox_account_watcher *watcher = account->watchers; watcher != NULL;) {
        const nethernet_xbox_account_watcher *next = watcher->next;
        watcher->on_tokens(watcher->context);
        watcher = next;
    }

    chain_report(account, NETHERNET_STATUS_OK);
}

/* Runs a step, skipping those whose tokens are still valid. */
static void chain_step(nethernet_xbox_account *account, nethernet_xbox_stage stage)
{
    if (stage == NETHERNET_XBOX_STAGE_DEVICE_TOKEN && chain_valid(account, account->device_token.not_after)) {
        stage = NETHERNET_XBOX_STAGE_SISU;
    }

    if (stage == NETHERNET_XBOX_STAGE_DISCOVERY && account->auth_service[0] != '\0') {
        stage = NETHERNET_XBOX_STAGE_PLAYFAB;
    }

    switch (stage) {
    case NETHERNET_XBOX_STAGE_DEVICE_CODE:
        chain_request_device_code(account);

        break;
    case NETHERNET_XBOX_STAGE_POLL:
        chain_poll(account);

        break;
    case NETHERNET_XBOX_STAGE_REFRESH:
        chain_refresh(account);

        break;
    case NETHERNET_XBOX_STAGE_DEVICE_TOKEN:
    case NETHERNET_XBOX_STAGE_SISU:
    case NETHERNET_XBOX_STAGE_PLAYFAB_XSTS:
        chain_signed_step(account, stage);

        break;
    case NETHERNET_XBOX_STAGE_DISCOVERY:
        if (!chain_send(account, stage,
                        &(chain_request){
                            .url = account->addresses.discovery,
                            .method = NETHERNET_HTTP_METHOD_GET,
                            .content_type = NULL,
                            .body = NULL,
                            .body_size = 0,
                            .headers = NETHERNET_HTTP_ACCEPT_JSON,
                        })) {
            chain_fail(account, NETHERNET_STATUS_OUT_OF_MEMORY);
        }

        break;
    case NETHERNET_XBOX_STAGE_PLAYFAB:
        chain_playfab(account);

        break;
    case NETHERNET_XBOX_STAGE_MINECRAFT:
        chain_minecraft(account);

        break;
    case NETHERNET_XBOX_STAGE_IDLE:
        chain_signed_in(account);

        break;
    case NETHERNET_XBOX_STAGE_CLOSED:
        break;
    }
}

static void chain_store_live(nethernet_xbox_account *account, const nethernet_live_token *token)
{
    const bool rotated =
        token->refresh_token[0] != '\0' && strcmp(token->refresh_token, account->live.refresh_token) != 0;
    memcpy(account->live.access_token, token->access_token, sizeof(account->live.access_token));

    if (token->refresh_token[0] != '\0') {
        memcpy(account->live.refresh_token, token->refresh_token, sizeof(account->live.refresh_token));
    }

    account->live_expires = nethernet_xbox_clock_now_s(&account->clock) + token->expires_in_s;

    if (rotated && account->events.on_refresh_token != NULL) {
        account->events.on_refresh_token(account, account->live.refresh_token, account->events.user);
    }
}

/* The refresh token was refused. Only invalid_grant says that it will never work again; before the first sign-in the
 * user can still answer a code, and later the token is worth another try. */
static void chain_on_refresh_refused(nethernet_xbox_account *account, const char *error)
{
    const bool revoked = strcmp(error, CHAIN_ERROR_INVALID_GRANT) == 0;
    const bool codes = account->events.on_device_code != NULL;

    if (!revoked && (account->ready || !codes)) {
        chain_fail(account, NETHERNET_STATUS_AUTH_FAILED);

        return;
    }

    chain_log(account, NETHERNET_LOG_LEVEL_WARNING, "refresh token refused", NETHERNET_STATUS_AUTH_FAILED);

    if (revoked) {
        nethernet_secure_zero(account->live.refresh_token, sizeof(account->live.refresh_token));
    }

    if (account->ready && account->events.on_signed_out != NULL) {
        account->events.on_signed_out(account, NETHERNET_STATUS_AUTH_FAILED, account->events.user);
    }

    if (codes) {
        chain_step(account, NETHERNET_XBOX_STAGE_DEVICE_CODE);

        return;
    }

    /* Nobody would see a code: the account waits to be closed. */
    account->stage = NETHERNET_XBOX_STAGE_IDLE;

    if (!account->ready) {
        chain_report(account, NETHERNET_STATUS_AUTH_FAILED);
    }
}

/* Answers of the Microsoft account endpoints are OAuth documents also with error statuses. */
static void chain_on_live(nethernet_xbox_account *account, const nethernet_http_message *response)
{
    nethernet_live_token *token = &account->incoming;
    const char *body = (const char *)response->body;

    if (account->stage == NETHERNET_XBOX_STAGE_DEVICE_CODE) {
        if (response->status != NETHERNET_HTTP_OK ||
            nethernet_live_device_code_read(body, response->body_size, &account->device_code) != NETHERNET_STATUS_OK) {
            chain_fail(account, NETHERNET_STATUS_AUTH_FAILED);

            return;
        }

        account->device_code_expires = nethernet_xbox_clock_now_s(&account->clock) + account->device_code.expires_in_s;
        account->stage = NETHERNET_XBOX_STAGE_POLL;
        chain_schedule(account, (uint32_t)(account->device_code.interval_s * 1000));

        if (account->events.on_device_code != NULL) {
            account->events.on_device_code(account, account->device_code.verification_uri,
                                           account->device_code.user_code, (uint32_t)account->device_code.expires_in_s,
                                           account->events.user);
        }

        return;
    }

    if (nethernet_live_token_read(body, response->body_size, token) != NETHERNET_STATUS_OK) {
        chain_retry_later(account, NETHERNET_STATUS_MALFORMED);

        return;
    }

    if (account->stage == NETHERNET_XBOX_STAGE_POLL && token->error[0] != '\0') {
        const bool pending = strcmp(token->error, CHAIN_ERROR_PENDING) == 0;
        const bool slower = strcmp(token->error, CHAIN_ERROR_SLOW_DOWN) == 0;
        account->device_code.interval_s += slower ? NETHERNET_LIVE_POLL_INTERVAL_S : 0;

        if (pending || slower) {
            chain_schedule(account, (uint32_t)(account->device_code.interval_s * 1000));
        } else {
            chain_fail(account, strcmp(token->error, CHAIN_ERROR_EXPIRED) == 0 ? NETHERNET_STATUS_TIMED_OUT
                                                                               : NETHERNET_STATUS_AUTH_FAILED);
        }

        return;
    }

    if (token->error[0] != '\0') {
        chain_on_refresh_refused(account, token->error);

        return;
    }

    chain_store_live(account, token);
    chain_step(account, NETHERNET_XBOX_STAGE_DEVICE_TOKEN);
}

static nethernet_status chain_read_discovery(nethernet_xbox_account *account, const nethernet_http_message *response)
{
    const char *body = (const char *)response->body;
    nethernet_status status = nethernet_discovery_document_setting(
        account->allocator, body, response->body_size, NETHERNET_DISCOVERY_SERVICE_AUTH,
        NETHERNET_DISCOVERY_SETTING_SERVICE_URI, account->auth_service, sizeof(account->auth_service));

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_discovery_document_setting(account->allocator, body, response->body_size,
                                                      NETHERNET_DISCOVERY_SERVICE_AUTH,
                                                      NETHERNET_DISCOVERY_SETTING_TITLE_ID, account->playfab_title_id,
                                                      sizeof(account->playfab_title_id));
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_discovery_document_setting(account->allocator, body, response->body_size,
                                                      NETHERNET_DISCOVERY_SERVICE_AUTH,
                                                      NETHERNET_DISCOVERY_SETTING_ISSUER, account->auth_issuer,
                                                      sizeof(account->auth_issuer));
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_discovery_document_setting(account->allocator, body, response->body_size,
                                                      NETHERNET_DISCOVERY_SERVICE_SIGNALING,
                                                      NETHERNET_DISCOVERY_SETTING_SERVICE_URI,
                                                      account->signaling_service, sizeof(account->signaling_service));
    }

    if (status != NETHERNET_STATUS_OK) {
        account->auth_service[0] = '\0';
    }

    return status;
}

static nethernet_xbox_stage chain_advance(nethernet_xbox_account *account, const nethernet_http_message *response,
                                          nethernet_status *out_status)
{
    const char *body = (const char *)response->body;
    const size_t size = response->body_size;

    switch (account->stage) {
    case NETHERNET_XBOX_STAGE_DEVICE_TOKEN:
        *out_status = nethernet_xbox_token_read(body, size, &account->device_token);

        return NETHERNET_XBOX_STAGE_SISU;
    case NETHERNET_XBOX_STAGE_SISU:
        *out_status = nethernet_sisu_tokens_read(body, size, &account->sisu);

        return NETHERNET_XBOX_STAGE_PLAYFAB_XSTS;
    case NETHERNET_XBOX_STAGE_PLAYFAB_XSTS:
        *out_status = nethernet_xbox_token_read(body, size, &account->playfab_xsts);
        *out_status = *out_status == NETHERNET_STATUS_OK && account->playfab_xsts.user_hash[0] == '\0'
                          ? NETHERNET_STATUS_MALFORMED
                          : *out_status;

        return NETHERNET_XBOX_STAGE_DISCOVERY;
    case NETHERNET_XBOX_STAGE_DISCOVERY:
        *out_status = chain_read_discovery(account, response);

        return NETHERNET_XBOX_STAGE_PLAYFAB;
    case NETHERNET_XBOX_STAGE_PLAYFAB:
        *out_status = nethernet_playfab_login_read(body, size, &account->playfab);

        return NETHERNET_XBOX_STAGE_MINECRAFT;
    case NETHERNET_XBOX_STAGE_MINECRAFT:
        *out_status = nethernet_minecraft_token_read(body, size, &account->minecraft);

        return NETHERNET_XBOX_STAGE_IDLE;
    default:
        *out_status = NETHERNET_STATUS_INVALID_STATE;

        return NETHERNET_XBOX_STAGE_IDLE;
    }
}

static bool chain_stage_is_signed(const nethernet_xbox_stage stage)
{
    return stage == NETHERNET_XBOX_STAGE_DEVICE_TOKEN || stage == NETHERNET_XBOX_STAGE_SISU ||
           stage == NETHERNET_XBOX_STAGE_PLAYFAB_XSTS;
}

static void chain_on_response(void *context, const nethernet_status status, const nethernet_http_message *response)
{
    nethernet_xbox_account *account = context;
    account->fetch = NULL;

    if (account->stage == NETHERNET_XBOX_STAGE_CLOSED) {
        return;
    }

    const bool corrected = status == NETHERNET_STATUS_OK &&
                           nethernet_xbox_clock_observe(&account->clock, response, nethernet_xbox_clock_system_s());

    if (status != NETHERNET_STATUS_OK || response->status == NETHERNET_HTTP_TOO_MANY_REQUESTS ||
        response->status >= NETHERNET_HTTP_INTERNAL_SERVER_ERROR) {
        chain_retry_later(account, status != NETHERNET_STATUS_OK ? status : NETHERNET_STATUS_SIGNALING_FAILED);

        return;
    }

    /* A signature refused while the clock was wrong is sent again with the corrected time. */
    if (corrected && response->status >= NETHERNET_HTTP_BAD_REQUEST && chain_stage_is_signed(account->stage)) {
        chain_log(account, NETHERNET_LOG_LEVEL_INFO, "clock corrected from the service", NETHERNET_STATUS_OK);
        chain_step(account, account->stage);

        return;
    }

    const bool live = account->stage == NETHERNET_XBOX_STAGE_DEVICE_CODE ||
                      account->stage == NETHERNET_XBOX_STAGE_POLL || account->stage == NETHERNET_XBOX_STAGE_REFRESH;

    if (live) {
        chain_on_live(account, response);

        return;
    }

    if (!nethernet_http_status_is_success(response->status)) {
        chain_fail(account, NETHERNET_STATUS_AUTH_FAILED);

        return;
    }

    nethernet_status read = NETHERNET_STATUS_OK;
    const nethernet_xbox_stage next = chain_advance(account, response, &read);

    if (read != NETHERNET_STATUS_OK) {
        chain_fail(account, NETHERNET_STATUS_AUTH_FAILED);

        return;
    }

    chain_step(account, next);
}

/* The timer resumes polling or a retry, or starts a renewal from the token refresh. */
static void chain_timer(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_xbox_account *account = context;

    if (account->stage == NETHERNET_XBOX_STAGE_POLL) {
        chain_step(account, NETHERNET_XBOX_STAGE_POLL);
    } else if (account->stage == NETHERNET_XBOX_STAGE_IDLE) {
        chain_step(account,
                   account->live.refresh_token[0] != '\0' ? NETHERNET_XBOX_STAGE_REFRESH
                                                          : NETHERNET_XBOX_STAGE_DEVICE_CODE);
    } else if (account->fetch == NULL && account->stage != NETHERNET_XBOX_STAGE_CLOSED) {
        chain_step(account, account->stage);
    }
}

void nethernet_xbox_account_begin(nethernet_xbox_account *account)
{
    nethernet_timer_init(&account->timer, chain_timer, account);
    account->retry_ms = NETHERNET_XBOX_RETRY_MIN_MS;
    chain_step(account,
               account->live.refresh_token[0] != '\0' ? NETHERNET_XBOX_STAGE_REFRESH
                                                      : NETHERNET_XBOX_STAGE_DEVICE_CODE);
}

void nethernet_xbox_account_stop(nethernet_xbox_account *account)
{
    account->stage = NETHERNET_XBOX_STAGE_CLOSED;
    nethernet_timer_wheel_cancel(nethernet_worker_timers(account->worker), &account->timer);

    if (account->fetch != NULL) {
        nethernet_http_fetch_cancel(account->fetch);
        account->fetch = NULL;
    }
}

nethernet_status nethernet_xbox_account_sign(const nethernet_xbox_account *account, const char *method, const char *url,
                                             const char *authorization, const void *body, const size_t body_size,
                                             char out[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE])
{
    const nethernet_xbox_signed_request request = {
        .unix_time_ns = nethernet_xbox_clock_now_ns(&account->clock),
        .method = method,
        .target = nethernet_xbox_signature_target(url),
        .authorization = authorization,
        .body = body,
        .body_size = body_size,
    };

    return nethernet_xbox_signature_compute(account->allocator, &account->proof_key, &request, out);
}

bool nethernet_xbox_account_is_ready(const nethernet_xbox_account *account)
{
    return account->ready && account->stage != NETHERNET_XBOX_STAGE_CLOSED &&
           account->minecraft.valid_until > nethernet_xbox_clock_now_s(&account->clock);
}
