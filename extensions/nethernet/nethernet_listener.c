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
 * @file nethernet_listener.c
 * @brief Listeners: the callbacks of libnethernet, Runtime::listen() and the methods of Listener and JoinRequest.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "nethernet_keys.h"

/* Makes the JoinRequest a filter receives. */
static void php_nethernet_join_request_object(const nethernet_join_request *request, zval *out)
{
    zval value;

    object_init_ex(out, php_nethernet_ce_join_request);
    ZVAL_OBJ_COPY(&value, php_nethernet_enum_case(php_nethernet_ce_signaling_form, (int)request->form));
    php_nethernet_property_init(out, NETHERNET_PROPERTY_FORM, &value);
    ZVAL_STRING(&value, request->network_id != NULL ? request->network_id : "");
    php_nethernet_property_init(out, NETHERNET_PROPERTY_NETWORK_ID, &value);
    php_nethernet_format_address(&request->signaling_peer, &value);
    php_nethernet_property_init(out, NETHERNET_PROPERTY_REMOTE_ADDRESS, &value);
    ZVAL_BOOL(&value, request->player_verified);
    php_nethernet_property_init(out, NETHERNET_PROPERTY_IS_PLAYER_VERIFIED, &value);

    if (request->player_claims != NULL) {
        ZVAL_STRINGL(&value, request->player_claims, request->player_claims_size);
    } else {
        ZVAL_NULL(&value);
    }

    php_nethernet_property_init(out, NETHERNET_PROPERTY_PLAYER_CLAIMS, &value);
}

/* Asks the filter of a listener whether to admit a join; without a filter every join is admitted. */
static bool php_nethernet_listener_admits(php_nethernet_link *link, const nethernet_join_request *request)
{
    zval argument;

    if (Z_ISUNDEF(link->filter)) {
        return true;
    }

    php_nethernet_join_request_object(request, &argument);

    /* A filter that throws refuses the join. */
    const bool admitted = php_nethernet_call(link->core, &link->filter, 1, &argument);

    zval_ptr_dtor(&argument);

    return admitted;
}

static bool php_nethernet_listener_on_join(nethernet_listener *listener, const nethernet_join_request *request,
                                           nethernet_session_events *out_events, void *user)
{
    php_nethernet_link *const link = user;

    (void)listener;

    if (link->object == NULL || link->core->dying || !php_nethernet_listener_admits(link, request)) {
        return false;
    }

    php_nethernet_link *const session = php_nethernet_session_link_create(link->core, link);

    session->verified = request->player_verified;

    if (request->player_claims != NULL) {
        session->claims = zend_string_init(request->player_claims, request->player_claims_size, false);
    }

    *out_events = php_nethernet_session_events_for(session);

    return true;
}

static void php_nethernet_listener_on_ready(nethernet_listener *listener, const nethernet_status status, void *user)
{
    php_nethernet_link *const link = user;

    (void)listener;
    link->ready = true;
    link->status = status;
    php_nethernet_wake(link->core, &link->opener);
}

static void php_nethernet_listener_on_closed(nethernet_listener *listener, void *user)
{
    php_nethernet_link *const link = user;

    (void)listener;
    link->closed = true;
    link->listener = NULL;
    php_nethernet_wake(link->core, &link->reader);
    php_nethernet_wake(link->core, &link->opener);
    php_nethernet_link_settle(link);
}

/** @brief What the options of listen() fill in. */
typedef struct php_nethernet_listener_settings {
    nethernet_listener_config config;     /**< Configuration, except for what the lists below hold. */
    php_nethernet_address_list addresses; /**< Public addresses. */
    php_nethernet_text_list stun;         /**< STUN servers. */
    php_nethernet_turn_list turn;         /**< TURN servers. */
    const zval *filter;                   /**< Callable that admits joins, or NULL. */
    const zval *xbox;                     /**< XboxAccount to listen with, or NULL. */
} php_nethernet_listener_settings;

/* "endpoint": an address, which also turns the endpoint on. The field is the configuration. */
static bool php_nethernet_read_endpoint(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                        const zval *value, void *field)
{
    nethernet_listener_config *const config = field;

    config->serve_endpoint = php_nethernet_read_address(option, place, value, &config->endpoint_address);

    return config->serve_endpoint;
}

/* "lan": whether to serve the local network, or the address to do it on. The field is the configuration. */
static bool php_nethernet_read_lan(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                   const zval *value, void *field)
{
    nethernet_listener_config *const config = field;

    if (Z_TYPE_P(value) == IS_STRING) {
        config->serve_lan = php_nethernet_read_address(option, place, value, &config->lan_address);

        return config->serve_lan;
    }

    if (Z_TYPE_P(value) != IS_TRUE && Z_TYPE_P(value) != IS_FALSE) {
        return php_nethernet_option_type_error(option, place, "string|bool", value);
    }

    config->serve_lan = Z_TYPE_P(value) == IS_TRUE;

    return true;
}

/* "xbox": an XboxAccount into a const zval *. */
static bool php_nethernet_read_xbox_account(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                            const zval *value, void *field)
{
    if (Z_TYPE_P(value) != IS_OBJECT || Z_OBJCE_P(value) != php_nethernet_ce_account) {
        return php_nethernet_option_type_error(option, place, ZSTR_VAL(php_nethernet_ce_account->name), value);
    }

    *(const zval **)field = value;

    return true;
}

static const php_nethernet_option php_nethernet_listener_options[] = {
    {NETHERNET_KEY_ENDPOINT, php_nethernet_read_endpoint, offsetof(php_nethernet_listener_settings, config), 0, 0},
    {NETHERNET_KEY_LAN, php_nethernet_read_lan, offsetof(php_nethernet_listener_settings, config), 0, 0},
    {NETHERNET_KEY_XBOX, php_nethernet_read_xbox_account, offsetof(php_nethernet_listener_settings, xbox), 0, 0},
    {NETHERNET_KEY_SESSION_ADDRESS, php_nethernet_read_address,
     offsetof(php_nethernet_listener_settings, config.session_address), 0, 0},
    {NETHERNET_KEY_NETWORK_ID, php_nethernet_read_network_id,
     offsetof(php_nethernet_listener_settings, config.network_id), 0, 0},
    {NETHERNET_KEY_PUBLIC_ADDRESSES, php_nethernet_read_address_list,
     offsetof(php_nethernet_listener_settings, addresses), 0, 0},
    {NETHERNET_KEY_STUN_SERVERS, php_nethernet_read_text_list, offsetof(php_nethernet_listener_settings, stun), 0, 0},
    {NETHERNET_KEY_TURN_SERVERS, php_nethernet_read_turn_servers, offsetof(php_nethernet_listener_settings, turn), 0,
     0},
    {NETHERNET_KEY_RELAY_ONLY, php_nethernet_read_bool, offsetof(php_nethernet_listener_settings, config.relay_only), 0,
     0},
    {NETHERNET_KEY_MAX_SESSIONS, php_nethernet_read_uint32,
     offsetof(php_nethernet_listener_settings, config.max_sessions), 1, UINT32_MAX},
    {NETHERNET_KEY_OFFER_RATE_PER_ADDRESS, php_nethernet_read_uint32,
     offsetof(php_nethernet_listener_settings, config.offer_rate_per_address), 0, NETHERNET_LISTENER_OFFER_RATE_LIMIT},
    {NETHERNET_KEY_OFFER_RATE_TOTAL, php_nethernet_read_uint32,
     offsetof(php_nethernet_listener_settings, config.offer_rate_total), 0, NETHERNET_LISTENER_OFFER_RATE_LIMIT},
    {NETHERNET_KEY_LIMITS, php_nethernet_read_limits, offsetof(php_nethernet_listener_settings, config.limits), 0, 0},
    {NETHERNET_KEY_IDENTITY_KEY, php_nethernet_read_identity_key,
     offsetof(php_nethernet_listener_settings, config.identity_key), 0, 0},
    {NETHERNET_KEY_IDENTITY_DOMAIN, php_nethernet_read_text,
     offsetof(php_nethernet_listener_settings, config.identity_domain), 0, 0},
    {NETHERNET_KEY_TLS_CERTIFICATE, php_nethernet_read_text,
     offsetof(php_nethernet_listener_settings, config.tls_certificate_pem), 0, 0},
    {NETHERNET_KEY_TLS_PRIVATE_KEY, php_nethernet_read_text,
     offsetof(php_nethernet_listener_settings, config.tls_private_key_pem), 0, 0},
    {NETHERNET_KEY_REQUIRE_PLAYER_IDENTITY, php_nethernet_read_bool,
     offsetof(php_nethernet_listener_settings, config.require_player_identity), 0, 0},
    {NETHERNET_KEY_DOWNLOAD_SERVICE_KEYS, php_nethernet_read_bool,
     offsetof(php_nethernet_listener_settings, config.download_service_keys), 0, 0},
    {NETHERNET_KEY_SERVICE_KEYS, php_nethernet_read_text,
     offsetof(php_nethernet_listener_settings, config.service_keys_jwks), 0, 0},
    {NETHERNET_KEY_SERVICE_DISCOVERY_URL, php_nethernet_read_text,
     offsetof(php_nethernet_listener_settings, config.service_discovery_url), 0, 0},
    {NETHERNET_KEY_SERVICE_ISSUER, php_nethernet_read_text,
     offsetof(php_nethernet_listener_settings, config.service_issuer), 0, 0},
    {NETHERNET_KEY_SERVICE_KEYS_REFRESH_MS, php_nethernet_read_uint32,
     offsetof(php_nethernet_listener_settings, config.service_keys_refresh_ms), 1, UINT32_MAX},
    {NETHERNET_KEY_TRUST_ANCHORS, php_nethernet_read_text,
     offsetof(php_nethernet_listener_settings, config.trust_anchors_pem), 0, 0},
    {NETHERNET_KEY_FILTER, php_nethernet_read_callable, offsetof(php_nethernet_listener_settings, filter), 0, 0},
    {NETHERNET_KEY_PUBLISH_XBOX_SESSION, php_nethernet_read_bool,
     offsetof(php_nethernet_listener_settings, config.publish_xbox_session), 0, 0},
    {NETHERNET_KEY_XBOX_JOINABILITY, php_nethernet_read_xbox_joinability,
     offsetof(php_nethernet_listener_settings, config.xbox_joinability), 0, 0},
    {NETHERNET_KEY_XBOX_SIGNALING, php_nethernet_read_xbox_signaling,
     offsetof(php_nethernet_listener_settings, config.xbox_signaling), 0, 0},
};

/* Reads the options of listen() over the defaults. Returns false after throwing. */
static bool php_nethernet_listener_settings_read(const HashTable *given, php_nethernet_listener_settings *out)
{
    nethernet_listener_config *const config = &out->config;

    memset(out, 0, sizeof(*out));
    nethernet_listener_config_init(config);
    config->serve_endpoint = false;
    config->publish_xbox_session = true;

    const php_nethernet_option_group groups[] = {
        {php_nethernet_listener_options, PHP_NETHERNET_COUNT(php_nethernet_listener_options), out},
        php_nethernet_announcement_group(&config->announcement),
    };

    if (!php_nethernet_options_read(given, 1, groups, PHP_NETHERNET_COUNT(groups))) {
        return false;
    }

    if (out->xbox != NULL) {
        config->xbox_account = php_nethernet_account_of(out->xbox);
        config->serve_xbox = config->xbox_account != NULL;

        if (!config->serve_xbox) {
            return false;
        }
    }

    /* libnethernet refuses to publish without an account, instead of having nothing to publish. */
    config->publish_xbox_session = config->publish_xbox_session && config->serve_xbox;
    config->public_addresses = out->addresses.count != 0 ? out->addresses.addresses : NULL;
    config->public_address_count = out->addresses.count;
    config->stun_servers = out->stun.count != 0 ? out->stun.texts : NULL;
    config->stun_server_count = out->stun.count;
    config->turn_servers = out->turn.count != 0 ? out->turn.servers : NULL;
    config->turn_server_count = out->turn.count;

    return true;
}

/* Creates the listener of a link; one without a key of its own gets one for its lifetime. libnethernet copies the
 * configuration. */
static nethernet_status php_nethernet_listener_start(php_nethernet_link *link, nethernet_listener_config *config)
{
    uint8_t generated[NETHERNET_IDENTITY_KEY_SIZE];
    nethernet_status status = NETHERNET_STATUS_OK;
    const nethernet_listener_events events = {
        .on_ready = php_nethernet_listener_on_ready,
        .on_join = php_nethernet_listener_on_join,
        .on_closed = php_nethernet_listener_on_closed,
        .user = link,
    };

    if (config->identity_key == NULL) {
        status = nethernet_identity_key_generate(generated);
        config->identity_key = generated;
    }

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_listener_create(link->core->runtime, config, &events, &link->listener);
    }

    ZEND_SECURE_ZERO(generated, sizeof(generated));

    return status;
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, listen)
{
    HashTable *options = NULL;
    php_nethernet_listener_settings settings;

    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_ARRAY_HT(options)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL || !php_nethernet_may_wait() || !php_nethernet_listener_settings_read(options, &settings)) {
        RETURN_THROWS();
    }

    php_nethernet_link *const link = php_nethernet_link_create(core, PHP_NETHERNET_LINK_LISTENER);

    php_nethernet_announcement_pick(options, &link->announcement);

    if (settings.filter != NULL) {
        ZVAL_COPY(&link->filter, settings.filter);
    }

    if (settings.xbox != NULL) {
        ZVAL_COPY(&link->xbox, settings.xbox);
    }

    object_init_ex(return_value, php_nethernet_ce_listener);
    php_nethernet_object_from(Z_OBJ_P(return_value))->link = link;
    link->object = Z_OBJ_P(return_value);

    const nethernet_status status = php_nethernet_listener_start(link, &settings.config);

    if (status != NETHERNET_STATUS_OK) {
        link->closed = true;
        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);
        php_nethernet_throw(status);
        RETURN_THROWS();
    }

    if (!link->ready && !link->closed && !php_nethernet_await(core, &link->opener)) {
        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);
        RETURN_THROWS();
    }

    if (link->status != NETHERNET_STATUS_OK || link->closed) {
        const nethernet_status failure = link->status != NETHERNET_STATUS_OK ? link->status : NETHERNET_STATUS_CLOSED;

        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);
        php_nethernet_throw(failure);
        RETURN_THROWS();
    }
}

PHP_METHOD(BetterAltay_Nethernet_JoinRequest, __construct)
{
    ZEND_PARSE_PARAMETERS_NONE();
}

PHP_METHOD(BetterAltay_Nethernet_Listener, __construct)
{
    ZEND_PARSE_PARAMETERS_NONE();
}

PHP_METHOD(BetterAltay_Nethernet_Listener, accept)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    while (link->accepted_count == 0 && !link->closed) {
        if (!php_nethernet_await(link->core, &link->reader)) {
            RETURN_THROWS();
        }
    }

    if (link->accepted_count == 0) {
        RETURN_NULL();
    }

    zend_object *const session = link->accepted[0];

    memmove(link->accepted, link->accepted + 1, --link->accepted_count * sizeof(zend_object *));
    RETURN_OBJ(session);
}

PHP_METHOD(BetterAltay_Nethernet_Listener, close)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->listener != NULL) {
        nethernet_listener_close(link->listener);
    }
}

PHP_METHOD(BetterAltay_Nethernet_Listener, isClosed)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    RETURN_BOOL(link->closed);
}

/* Writes an address a listener is bound to; "" when it is closed or was not told to listen there. */
static void php_nethernet_listener_address(const php_nethernet_link *link,
                                           nethernet_address (*read)(const nethernet_listener *listener), zval *out)
{
    const nethernet_address address = link->listener != NULL ? read(link->listener) : (nethernet_address){0};

    if (address.port == 0) {
        ZVAL_EMPTY_STRING(out);

        return;
    }

    php_nethernet_format_address(&address, out);
}

PHP_METHOD(BetterAltay_Nethernet_Listener, endpointAddress)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    php_nethernet_listener_address(link, nethernet_listener_endpoint_address, return_value);
}

PHP_METHOD(BetterAltay_Nethernet_Listener, lanAddress)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    php_nethernet_listener_address(link, nethernet_listener_lan_address, return_value);
}

PHP_METHOD(BetterAltay_Nethernet_Listener, networkId)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->listener == NULL) {
        RETURN_EMPTY_STRING();
    }

    RETURN_STR(zend_u64_to_str(nethernet_listener_network_id(link->listener)));
}

PHP_METHOD(BetterAltay_Nethernet_Listener, announce)
{
    HashTable *given = NULL;
    nethernet_announcement announcement = {0};
    const php_nethernet_option_group group = php_nethernet_announcement_group(&announcement);

    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_ARRAY_HT(given)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->listener == NULL) {
        php_nethernet_throw(NETHERNET_STATUS_CLOSED);
        RETURN_THROWS();
    }

    /* What the new announcement leaves out keeps the value the listener was opened with. */
    if (!php_nethernet_options_read(Z_ARRVAL(link->announcement), 1, &group, 1) ||
        !php_nethernet_options_read(given, 1, &group, 1)) {
        RETURN_THROWS();
    }

    const nethernet_status status = nethernet_listener_set_announcement(link->listener, &announcement);

    if (status != NETHERNET_STATUS_OK) {
        php_nethernet_throw(status);
        RETURN_THROWS();
    }
}
