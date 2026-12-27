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
 * @file nethernet_xbox.c
 * @brief BetterAltay\Nethernet\XboxAccount: the sign-in of an Xbox account, for listeners and dials that use Xbox Live.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "Zend/zend_exceptions.h"

#include "nethernet_keys.h"

#include "nethernet_xbox_arginfo.h"

zend_class_entry *php_nethernet_ce_account;
zend_class_entry *php_nethernet_ce_xbox_joinability;
zend_class_entry *php_nethernet_ce_xbox_signaling;

static void php_nethernet_account_on_device_code(nethernet_xbox_account *account, const char *verification_uri,
                                                 const char *user_code, const uint32_t expires_in_s, void *user)
{
    php_nethernet_link *const link = user;
    zval arguments[3];

    (void)account;

    if (Z_ISUNDEF(link->on_device_code)) {
        return;
    }

    ZVAL_STRING(&arguments[0], verification_uri != NULL ? verification_uri : "");
    ZVAL_STRING(&arguments[1], user_code != NULL ? user_code : "");
    ZVAL_LONG(&arguments[2], (zend_long)expires_in_s);

    (void)php_nethernet_call(link->core, &link->on_device_code, 3, arguments);

    zval_ptr_dtor(&arguments[0]);
    zval_ptr_dtor(&arguments[1]);
}

static void php_nethernet_account_on_refresh_token(nethernet_xbox_account *account, const char *refresh_token,
                                                   void *user)
{
    php_nethernet_link *const link = user;
    zval argument;

    (void)account;

    if (Z_ISUNDEF(link->on_refresh_token)) {
        return;
    }

    ZVAL_STRING(&argument, refresh_token != NULL ? refresh_token : "");

    (void)php_nethernet_call(link->core, &link->on_refresh_token, 1, &argument);

    zval_ptr_dtor(&argument);
}

static void php_nethernet_account_on_ready(nethernet_xbox_account *account, const nethernet_status status,
                                           const nethernet_xbox_profile *profile, void *user)
{
    php_nethernet_link *const link = user;

    (void)account;
    link->status = status;
    link->ready = true;

    if (status == NETHERNET_STATUS_OK && profile != NULL) {
        zval_ptr_dtor(&link->profile);
        array_init(&link->profile);
        add_assoc_string(&link->profile, NETHERNET_KEY_XUID, profile->xuid != NULL ? profile->xuid : "");
        add_assoc_string(&link->profile, NETHERNET_KEY_GAMERTAG, profile->gamertag != NULL ? profile->gamertag : "");
        add_assoc_string(&link->profile, NETHERNET_KEY_USER_HASH, profile->user_hash != NULL ? profile->user_hash : "");
    }

    php_nethernet_wake(link->core, &link->opener);
}

static void php_nethernet_account_on_signed_out(nethernet_xbox_account *account, const nethernet_status status,
                                                void *user)
{
    php_nethernet_link *const link = user;

    (void)account;
    (void)status;

    if (!Z_ISUNDEF(link->on_signed_out)) {
        (void)php_nethernet_call(link->core, &link->on_signed_out, 0, NULL);
    }
}

static void php_nethernet_account_on_closed(nethernet_xbox_account *account, void *user)
{
    php_nethernet_link *const link = user;

    (void)account;
    link->closed = true;
    link->account = NULL;
    php_nethernet_wake(link->core, &link->opener);
    php_nethernet_link_settle(link);
}

/** @brief What the options of a sign-in fill in. */
typedef struct php_nethernet_account_settings {
    nethernet_xbox_account_config config; /**< Configuration, except for the endpoints. */
    nethernet_xbox_endpoints endpoints;   /**< Service addresses; NULL keeps the default of one. */
    const zval *on_device_code;           /**< Callable told the sign-in code, or NULL. */
    const zval *on_refresh_token;         /**< Callable told each new refresh token, or NULL. */
    const zval *on_signed_out;            /**< Callable told that a person has to sign in again, or NULL. */
} php_nethernet_account_settings;

static const php_nethernet_option php_nethernet_endpoint_options[] = {
    {NETHERNET_KEY_LIVE_DEVICE_CODE, php_nethernet_read_text,
     offsetof(nethernet_xbox_endpoints, live_device_code), 0, 0},
    {NETHERNET_KEY_LIVE_TOKEN, php_nethernet_read_text, offsetof(nethernet_xbox_endpoints, live_token), 0, 0},
    {NETHERNET_KEY_DEVICE_AUTHENTICATE, php_nethernet_read_text,
     offsetof(nethernet_xbox_endpoints, device_authenticate), 0, 0},
    {NETHERNET_KEY_SISU_AUTHORIZE, php_nethernet_read_text, offsetof(nethernet_xbox_endpoints, sisu_authorize), 0, 0},
    {NETHERNET_KEY_XSTS_AUTHORIZE, php_nethernet_read_text, offsetof(nethernet_xbox_endpoints, xsts_authorize), 0, 0},
    {NETHERNET_KEY_PLAYFAB, php_nethernet_read_text, offsetof(nethernet_xbox_endpoints, playfab), 0, 0},
    {NETHERNET_KEY_DISCOVERY, php_nethernet_read_text, offsetof(nethernet_xbox_endpoints, discovery), 0, 0},
    {NETHERNET_KEY_SESSION_DIRECTORY, php_nethernet_read_text,
     offsetof(nethernet_xbox_endpoints, session_directory), 0, 0},
    {NETHERNET_KEY_REAL_TIME_ACTIVITY, php_nethernet_read_text,
     offsetof(nethernet_xbox_endpoints, real_time_activity), 0, 0},
};

/* "endpoints": an array of service addresses into a nethernet_xbox_endpoints. */
static bool php_nethernet_read_endpoints(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                         const zval *value, void *field)
{
    return php_nethernet_option_nested(option, place, value, php_nethernet_endpoint_options,
                                       PHP_NETHERNET_COUNT(php_nethernet_endpoint_options), field);
}

static const php_nethernet_option php_nethernet_account_options[] = {
    {NETHERNET_KEY_REFRESH_TOKEN, php_nethernet_read_text,
     offsetof(php_nethernet_account_settings, config.refresh_token), 0, 0},
    {NETHERNET_KEY_ON_DEVICE_CODE, php_nethernet_read_callable,
     offsetof(php_nethernet_account_settings, on_device_code), 0, 0},
    {NETHERNET_KEY_ON_REFRESH_TOKEN, php_nethernet_read_callable,
     offsetof(php_nethernet_account_settings, on_refresh_token), 0, 0},
    {NETHERNET_KEY_ON_SIGNED_OUT, php_nethernet_read_callable,
     offsetof(php_nethernet_account_settings, on_signed_out), 0, 0},
    {NETHERNET_KEY_CLIENT_ID, php_nethernet_read_text,
     offsetof(php_nethernet_account_settings, config.client_id), 0, 0},
    {NETHERNET_KEY_DEVICE_TYPE, php_nethernet_read_text,
     offsetof(php_nethernet_account_settings, config.device_type), 0, 0},
    {NETHERNET_KEY_DEVICE_VERSION, php_nethernet_read_text,
     offsetof(php_nethernet_account_settings, config.device_version), 0, 0},
    {NETHERNET_KEY_USER_AGENT, php_nethernet_read_text,
     offsetof(php_nethernet_account_settings, config.user_agent), 0, 0},
    {NETHERNET_KEY_GAME_VERSION, php_nethernet_read_text,
     offsetof(php_nethernet_account_settings, config.game_version), 0, 0},
    {NETHERNET_KEY_TRUST_ANCHORS, php_nethernet_read_text,
     offsetof(php_nethernet_account_settings, config.trust_anchors_pem), 0, 0},
    {NETHERNET_KEY_TIMEOUT_MS, php_nethernet_read_uint32,
     offsetof(php_nethernet_account_settings, config.request_timeout_ms), 1, UINT32_MAX},
    {NETHERNET_KEY_ENDPOINTS, php_nethernet_read_endpoints, offsetof(php_nethernet_account_settings, endpoints), 0, 0},
};

void php_nethernet_xbox_account_create(php_nethernet_core *core, const HashTable *options, zval *return_value)
{
    php_nethernet_account_settings settings = {0};
    const php_nethernet_option_group group = {php_nethernet_account_options,
                                              PHP_NETHERNET_COUNT(php_nethernet_account_options), &settings};

    nethernet_xbox_account_config_init(&settings.config);
    settings.config.endpoints = &settings.endpoints;

    if (!php_nethernet_options_read(options, 1, &group, 1)) {
        return;
    }

    php_nethernet_link *const link = php_nethernet_link_create(core, PHP_NETHERNET_LINK_ACCOUNT);
    const nethernet_xbox_account_events events = {
        /* Without it libnethernet refuses a sign-in that would wait for a code nobody is told. */
        .on_device_code = settings.on_device_code != NULL ? php_nethernet_account_on_device_code : NULL,
        .on_refresh_token = php_nethernet_account_on_refresh_token,
        .on_ready = php_nethernet_account_on_ready,
        .on_signed_out = php_nethernet_account_on_signed_out,
        .on_closed = php_nethernet_account_on_closed,
        .user = link,
    };

    if (settings.on_device_code != NULL) {
        ZVAL_COPY(&link->on_device_code, settings.on_device_code);
    }

    if (settings.on_refresh_token != NULL) {
        ZVAL_COPY(&link->on_refresh_token, settings.on_refresh_token);
    }

    if (settings.on_signed_out != NULL) {
        ZVAL_COPY(&link->on_signed_out, settings.on_signed_out);
    }

    object_init_ex(return_value, php_nethernet_ce_account);
    php_nethernet_object_from(Z_OBJ_P(return_value))->link = link;
    link->object = Z_OBJ_P(return_value);

    const nethernet_status status =
        nethernet_xbox_account_create(core->runtime, &settings.config, &events, &link->account);

    if (status != NETHERNET_STATUS_OK) {
        link->closed = true;
        link->account = NULL;
        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);
        php_nethernet_throw(status);

        return;
    }

    /* Signing in with a device code lasts as long as the person takes to enter it. */
    if (!link->ready && !link->closed && !php_nethernet_await(core, &link->opener)) {
        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);

        return;
    }

    if (link->status != NETHERNET_STATUS_OK || link->closed) {
        const nethernet_status failure = link->status != NETHERNET_STATUS_OK ? link->status : NETHERNET_STATUS_CLOSED;

        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);
        php_nethernet_throw(failure);
    }
}

nethernet_xbox_account *php_nethernet_account_of(const zval *object)
{
    const php_nethernet_link *const link = php_nethernet_object_from(Z_OBJ_P(object))->link;

    if (link == NULL || link->account == NULL || link->closing) {
        php_nethernet_throw_message(NETHERNET_STATUS_CLOSED, -1,
                                    ZSTR_INIT_LITERAL("The Xbox account is closed", false));

        return NULL;
    }

    return link->account;
}

PHP_METHOD(BetterAltay_Nethernet_XboxAccount, __construct)
{
    ZEND_PARSE_PARAMETERS_NONE();
}

PHP_METHOD(BetterAltay_Nethernet_XboxAccount, profile)
{
    ZEND_PARSE_PARAMETERS_NONE();

    const php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (Z_TYPE(link->profile) == IS_ARRAY) {
        RETURN_COPY(&link->profile);
    }

    RETURN_EMPTY_ARRAY();
}

PHP_METHOD(BetterAltay_Nethernet_XboxAccount, close)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    link->closing = true;

    if (link->account != NULL) {
        nethernet_xbox_account_close(link->account);
    }
}

PHP_METHOD(BetterAltay_Nethernet_XboxAccount, isClosed)
{
    ZEND_PARSE_PARAMETERS_NONE();

    const php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    RETURN_BOOL(link->account == NULL);
}

zend_result php_nethernet_xbox_minit(void)
{
    php_nethernet_ce_xbox_joinability = register_class_BetterAltay_Nethernet_XboxJoinability();
    php_nethernet_ce_xbox_signaling = register_class_BetterAltay_Nethernet_XboxSignaling();
    php_nethernet_ce_account = register_class_BetterAltay_Nethernet_XboxAccount();
    php_nethernet_ce_account->create_object = php_nethernet_object_create;

    return SUCCESS;
}
