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
 * @file nethernet_dial.c
 * @brief Dials, LAN scans and endpoint queries: the methods of Runtime that reach out to a server.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "ext/standard/md5.h"
#include "nethernet_keys.h"

/* Asks the "trust" callable of a dial about a host key. */
static bool php_nethernet_dial_trusts(const uint8_t thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE], const char *domain,
                                      void *user)
{
    php_nethernet_link *const link = user;
    char hex[(NETHERNET_IDENTITY_THUMBPRINT_SIZE * 2) + 1];
    zval arguments[2];

    /* A dial whose object is gone has nobody to trust the host for. */
    if (link->object == NULL || link->core->dying) {
        return false;
    }

    make_digest_ex(hex, thumbprint, NETHERNET_IDENTITY_THUMBPRINT_SIZE);
    ZVAL_STRING(&arguments[0], hex);
    ZVAL_STRING(&arguments[1], domain != NULL ? domain : "");

    const bool trusted = php_nethernet_call(link->core, &link->trust, 2, arguments);

    zval_ptr_dtor(&arguments[0]);
    zval_ptr_dtor(&arguments[1]);

    return trusted;
}

/** @brief What the options of a dial fill in besides its configuration. */
typedef struct php_nethernet_dial_settings {
    php_nethernet_turn_list turn; /**< TURN servers. */
    const zval *trust;            /**< Callable that trusts a host key, or NULL. */
} php_nethernet_dial_settings;

static const php_nethernet_option php_nethernet_dial_options[] = {
    {NETHERNET_KEY_TRUST, php_nethernet_read_callable, offsetof(php_nethernet_dial_settings, trust), 0, 0},
    {NETHERNET_KEY_TURN_SERVERS, php_nethernet_read_turn_servers, offsetof(php_nethernet_dial_settings, turn), 0, 0},
};

/* The configurations of the dials are different structures with these members in common. */
#define PHP_NETHERNET_DIAL_OPTIONS(type)                                                                               \
    {NETHERNET_KEY_TIMEOUT_MS, php_nethernet_read_uint32, offsetof(type, signaling_timeout_ms), 1, UINT32_MAX},        \
    {NETHERNET_KEY_LOCAL_ADDRESS, php_nethernet_read_address, offsetof(type, local_address), 0, 0},                    \
    {NETHERNET_KEY_LIMITS, php_nethernet_read_limits, offsetof(type, limits), 0, 0},                                   \
    {NETHERNET_KEY_RELAY_ONLY, php_nethernet_read_bool, offsetof(type, relay_only), 0, 0}

#define PHP_NETHERNET_PLAYER_OPTIONS(type)                                                                             \
    {NETHERNET_KEY_PLAYER_TOKEN, php_nethernet_read_text, offsetof(type, player_token), 0, 0},                         \
    {NETHERNET_KEY_PLAYER_KEY, php_nethernet_read_identity_key, offsetof(type, player_key), 0, 0},                     \
    {NETHERNET_KEY_PLAYER_DOMAIN, php_nethernet_read_text, offsetof(type, player_domain), 0, 0}

static const php_nethernet_option php_nethernet_endpoint_dial_options[] = {
    PHP_NETHERNET_DIAL_OPTIONS(nethernet_endpoint_dial_config),
    PHP_NETHERNET_PLAYER_OPTIONS(nethernet_endpoint_dial_config),
    {NETHERNET_KEY_NETWORK_ID, php_nethernet_read_text, offsetof(nethernet_endpoint_dial_config, network_id), 0, 0},
    {NETHERNET_KEY_HOST, php_nethernet_read_text, offsetof(nethernet_endpoint_dial_config, host), 0, 0},
    {NETHERNET_KEY_HTTPS, php_nethernet_read_bool, offsetof(nethernet_endpoint_dial_config, https), 0, 0},
    {NETHERNET_KEY_TRUST_ANCHORS, php_nethernet_read_text, offsetof(nethernet_endpoint_dial_config, tls_anchors_pem), 0,
     0},
};

static const php_nethernet_option php_nethernet_lan_dial_options[] = {
    PHP_NETHERNET_DIAL_OPTIONS(nethernet_lan_dial_config),
    PHP_NETHERNET_PLAYER_OPTIONS(nethernet_lan_dial_config),
    {NETHERNET_KEY_NETWORK_ID, php_nethernet_read_network_id, offsetof(nethernet_lan_dial_config, network_id), 0, 0},
    {NETHERNET_KEY_SIGNALING_ADDRESS, php_nethernet_read_address,
     offsetof(nethernet_lan_dial_config, signaling_address), 0, 0},
};

static const php_nethernet_option php_nethernet_xbox_dial_options[] = {
    PHP_NETHERNET_DIAL_OPTIONS(nethernet_xbox_dial_config),
    {NETHERNET_KEY_NETWORK_ID, php_nethernet_read_text, offsetof(nethernet_xbox_dial_config, network_id), 0, 0},
    {NETHERNET_KEY_XBOX_SIGNALING, php_nethernet_read_xbox_signaling, offsetof(nethernet_xbox_dial_config, signaling),
     0, 0},
    {NETHERNET_KEY_SERVICE_IDENTITY, php_nethernet_read_bool, offsetof(nethernet_xbox_dial_config, service_identity), 0,
     0},
};

/* Reads the options of a dial: the table of its configuration and what every dial shares. Returns false after
 * throwing. */
static bool php_nethernet_dial_read(const HashTable *given, const uint32_t argument,
                                    const php_nethernet_option *options, const size_t count, void *config,
                                    php_nethernet_dial_settings *settings)
{
    const php_nethernet_option_group groups[] = {
        {options, count, config},
        {php_nethernet_dial_options, PHP_NETHERNET_COUNT(php_nethernet_dial_options), settings},
    };

    memset(settings, 0, sizeof(*settings));

    return php_nethernet_options_read(given, argument, groups, PHP_NETHERNET_COUNT(groups));
}

/* Makes the Session a dial returns and the link libnethernet reports to. */
static php_nethernet_link *php_nethernet_dial_begin(php_nethernet_core *core,
                                                    const php_nethernet_dial_settings *settings, zval *return_value)
{
    php_nethernet_link *const link = php_nethernet_session_link_create(core, NULL);

    /* The caller owns the object from the start; a dial has no accept queue to hand it over. */
    ZVAL_OBJ(return_value, link->pending);
    link->pending = NULL;

    if (settings->trust != NULL) {
        ZVAL_COPY(&link->trust, settings->trust);
    }

    return link;
}

/* Waits for a dial to open. On failure the return value is released and an exception is pending. */
static void php_nethernet_dial_finish(php_nethernet_core *core, php_nethernet_link *link, const nethernet_status status,
                                      zval *return_value)
{
    if (status != NETHERNET_STATUS_OK) {
        link->closed = true;
        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);
        php_nethernet_throw(status);

        return;
    }

    if (!link->open && !link->closed && !php_nethernet_await(core, &link->opener)) {
        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);

        return;
    }

    if (!link->open) {
        const int reason = link->close_reason;

        zval_ptr_dtor(return_value);
        ZVAL_NULL(return_value);
        php_nethernet_throw_message(
            NETHERNET_STATUS_CLOSED, reason,
            zend_strpprintf(0, "The session could not be opened: %s",
                            reason >= 0 ? nethernet_close_reason_name((nethernet_close_reason)reason) : "closed"));
    }
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, dial)
{
    zend_string *address = NULL;
    HashTable *options = NULL;
    nethernet_endpoint_dial_config config;
    php_nethernet_dial_settings settings;

    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_PATH_STR(address)
    Z_PARAM_OPTIONAL
    Z_PARAM_ARRAY_HT(options)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL || !php_nethernet_may_wait()) {
        RETURN_THROWS();
    }

    nethernet_endpoint_dial_config_init(&config);

    if (nethernet_address_parse(ZSTR_VAL(address), &config.server_address) != NETHERNET_STATUS_OK) {
        zend_argument_value_error(1, "must be an address such as \"203.0.113.7:19132\"");
        RETURN_THROWS();
    }

    /* The Host header of the signaling requests; a server behind a name needs the "host" option. */
    config.host = ZSTR_VAL(address);

    if (!php_nethernet_dial_read(options, 2, php_nethernet_endpoint_dial_options,
                                 PHP_NETHERNET_COUNT(php_nethernet_endpoint_dial_options), &config, &settings)) {
        RETURN_THROWS();
    }

    php_nethernet_link *const link = php_nethernet_dial_begin(core, &settings, return_value);

    config.turn_servers = settings.turn.count != 0 ? settings.turn.servers : NULL;
    config.turn_server_count = settings.turn.count;
    config.events = php_nethernet_session_events_for(link);
    config.trust_host = settings.trust != NULL ? php_nethernet_dial_trusts : NULL;
    config.trust_user = link;
    php_nethernet_dial_finish(core, link, nethernet_endpoint_dial(core->runtime, &config), return_value);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, dialLan)
{
    zend_string *address = NULL;
    zend_string *server_network_id = NULL;
    HashTable *options = NULL;
    nethernet_lan_dial_config config;
    php_nethernet_dial_settings settings;

    ZEND_PARSE_PARAMETERS_START(2, 3)
    Z_PARAM_PATH_STR(address)
    Z_PARAM_STR(server_network_id)
    Z_PARAM_OPTIONAL
    Z_PARAM_ARRAY_HT(options)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL || !php_nethernet_may_wait()) {
        RETURN_THROWS();
    }

    nethernet_lan_dial_config_init(&config);

    if (nethernet_address_parse(ZSTR_VAL(address), &config.server_address) != NETHERNET_STATUS_OK) {
        zend_argument_value_error(1, "must be an address such as \"192.168.1.20:7551\"");
        RETURN_THROWS();
    }

    if (!php_nethernet_parse_network_id(server_network_id, &config.server_network_id) ||
        config.server_network_id == 0) {
        zend_argument_value_error(2, "must be an unsigned decimal number of 64 bits other than 0");
        RETURN_THROWS();
    }

    if (!php_nethernet_dial_read(options, 3, php_nethernet_lan_dial_options,
                                 PHP_NETHERNET_COUNT(php_nethernet_lan_dial_options), &config, &settings)) {
        RETURN_THROWS();
    }

    php_nethernet_link *const link = php_nethernet_dial_begin(core, &settings, return_value);

    config.turn_servers = settings.turn.count != 0 ? settings.turn.servers : NULL;
    config.turn_server_count = settings.turn.count;
    config.events = php_nethernet_session_events_for(link);
    config.trust_host = settings.trust != NULL ? php_nethernet_dial_trusts : NULL;
    config.trust_user = link;
    php_nethernet_dial_finish(core, link, nethernet_lan_dial(core->runtime, &config), return_value);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, dialXbox)
{
    zval *account = NULL;
    zend_string *server_network_id = NULL;
    HashTable *options = NULL;
    nethernet_xbox_dial_config config;
    php_nethernet_dial_settings settings;

    ZEND_PARSE_PARAMETERS_START(2, 3)
    Z_PARAM_OBJECT_OF_CLASS(account, php_nethernet_ce_account)
    Z_PARAM_PATH_STR(server_network_id)
    Z_PARAM_OPTIONAL
    Z_PARAM_ARRAY_HT(options)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL || !php_nethernet_may_wait()) {
        RETURN_THROWS();
    }

    nethernet_xbox_dial_config_init(&config);
    config.server_network_id = ZSTR_VAL(server_network_id);

    if (!php_nethernet_dial_read(options, 3, php_nethernet_xbox_dial_options,
                                 PHP_NETHERNET_COUNT(php_nethernet_xbox_dial_options), &config, &settings)) {
        RETURN_THROWS();
    }

    config.account = php_nethernet_account_of(account);

    if (config.account == NULL) {
        RETURN_THROWS();
    }

    php_nethernet_link *const link = php_nethernet_dial_begin(core, &settings, return_value);

    config.turn_servers = settings.turn.count != 0 ? settings.turn.servers : NULL;
    config.turn_server_count = settings.turn.count;
    config.events = php_nethernet_session_events_for(link);
    config.trust_host = settings.trust != NULL ? php_nethernet_dial_trusts : NULL;
    config.trust_user = link;
    php_nethernet_dial_finish(core, link, nethernet_xbox_dial(core->runtime, &config), return_value);
}

/* ---- Operations: a LAN scan and an endpoint query ---------------------------------------------------- */

static void php_nethernet_announcement_array(const nethernet_announcement *announcement, zval *out)
{
    add_assoc_string(out, NETHERNET_KEY_NAME, announcement->name != NULL ? announcement->name : "");
    add_assoc_string(out, NETHERNET_KEY_LEVEL, announcement->level != NULL ? announcement->level : "");
    add_assoc_string(out, NETHERNET_KEY_VERSION, announcement->version != NULL ? announcement->version : "");
    add_assoc_long(out, NETHERNET_KEY_PROTOCOL, announcement->protocol);
    add_assoc_long(out, NETHERNET_KEY_PLAYERS, announcement->players);
    add_assoc_long(out, NETHERNET_KEY_MAX_PLAYERS, announcement->max_players);
    add_assoc_long(out, NETHERNET_KEY_GAME_TYPE, announcement->game_type);
}

static void php_nethernet_operation_done(php_nethernet_link *link, const nethernet_status status)
{
    link->status = status;
    link->ready = true;
    link->closed = true;
    php_nethernet_wake(link->core, &link->opener);
    php_nethernet_link_settle(link);
}

static void php_nethernet_scan_on_server(const nethernet_lan_server *server, void *user)
{
    php_nethernet_link *const link = user;
    zval entry;
    zval address;

    if (Z_TYPE(link->result) != IS_ARRAY) {
        return;
    }

    array_init(&entry);
    add_assoc_str(&entry, NETHERNET_KEY_NETWORK_ID, zend_u64_to_str(server->network_id));
    php_nethernet_format_address(&server->address, &address);
    add_assoc_zval(&entry, NETHERNET_KEY_ADDRESS, &address);
    php_nethernet_announcement_array(&server->announcement, &entry);
    add_assoc_bool(&entry, NETHERNET_KEY_EDITOR_WORLD, server->editor_world);
    add_assoc_bool(&entry, NETHERNET_KEY_HARDCORE, server->hardcore);
    add_assoc_bool(&entry, NETHERNET_KEY_ACCEPTS_ONLINE_AUTH, server->accepts_online_auth);
    add_assoc_bool(&entry, NETHERNET_KEY_ACCEPTS_SELF_SIGNED_AUTH, server->accepts_self_signed_auth);
    add_next_index_zval(&link->result, &entry);
}

static void php_nethernet_scan_on_done(const nethernet_status status, void *user)
{
    php_nethernet_operation_done(user, status);
}

static void php_nethernet_query_on_answer(const nethernet_status status, const nethernet_announcement *announcement,
                                          void *user)
{
    php_nethernet_link *const link = user;

    if (status == NETHERNET_STATUS_OK && announcement != NULL && Z_TYPE(link->result) == IS_ARRAY) {
        php_nethernet_announcement_array(announcement, &link->result);
    }

    php_nethernet_operation_done(link, status);
}

/* Waits for an operation and returns what it gathered, or throws its failure. */
static void php_nethernet_operation_finish(php_nethernet_core *core, php_nethernet_link *link,
                                           const nethernet_status started, zval *return_value)
{
    if (started != NETHERNET_STATUS_OK) {
        link->closed = true;
        php_nethernet_link_settle(link);
        php_nethernet_throw(started);

        return;
    }

    /* No object owns the link: the wait holds it, also when the Fiber is destroyed instead of resumed. */
    link->holds++;

    const bool resumed = link->ready || php_nethernet_await(core, &link->opener);

    if (resumed && link->status == NETHERNET_STATUS_OK) {
        ZVAL_COPY(return_value, &link->result);
    } else if (resumed) {
        php_nethernet_throw(link->status);
    }

    link->holds--;
    php_nethernet_link_settle(link);
}

static const php_nethernet_option php_nethernet_scan_options[] = {
    {NETHERNET_KEY_LOCAL_ADDRESS, php_nethernet_read_address, offsetof(nethernet_lan_scan_config, local_address), 0, 0},
    {NETHERNET_KEY_BROADCAST_ADDRESS, php_nethernet_read_address,
     offsetof(nethernet_lan_scan_config, broadcast_address), 0, 0},
    {NETHERNET_KEY_DURATION_MS, php_nethernet_read_uint32, offsetof(nethernet_lan_scan_config, duration_ms), 1,
     UINT32_MAX},
    {NETHERNET_KEY_INTERVAL_MS, php_nethernet_read_uint32, offsetof(nethernet_lan_scan_config, interval_ms), 1,
     UINT32_MAX},
};

PHP_METHOD(BetterAltay_Nethernet_Runtime, scanLan)
{
    HashTable *options = NULL;
    nethernet_lan_scan_config config;
    const php_nethernet_option_group group = {php_nethernet_scan_options,
                                              PHP_NETHERNET_COUNT(php_nethernet_scan_options), &config};

    ZEND_PARSE_PARAMETERS_START(0, 1)
    Z_PARAM_OPTIONAL
    Z_PARAM_ARRAY_HT(options)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL || !php_nethernet_may_wait()) {
        RETURN_THROWS();
    }

    nethernet_lan_scan_config_init(&config);

    if (!php_nethernet_options_read(options, 1, &group, 1)) {
        RETURN_THROWS();
    }

    php_nethernet_link *const link = php_nethernet_link_create(core, PHP_NETHERNET_LINK_OPERATION);

    array_init(&link->result);
    php_nethernet_operation_finish(core, link,
                                   nethernet_lan_scan(core->runtime, &config, php_nethernet_scan_on_server,
                                                      php_nethernet_scan_on_done, link), return_value);
}

static const php_nethernet_option php_nethernet_query_options[] = {
    {NETHERNET_KEY_HOST, php_nethernet_read_text, offsetof(nethernet_endpoint_query_config, host), 0, 0},
    {NETHERNET_KEY_HTTPS, php_nethernet_read_bool, offsetof(nethernet_endpoint_query_config, https), 0, 0},
    {NETHERNET_KEY_TRUST_ANCHORS, php_nethernet_read_text, offsetof(nethernet_endpoint_query_config, tls_anchors_pem),
     0, 0},
    {NETHERNET_KEY_TIMEOUT_MS, php_nethernet_read_uint32, offsetof(nethernet_endpoint_query_config, timeout_ms), 1,
     UINT32_MAX},
};

PHP_METHOD(BetterAltay_Nethernet_Runtime, query)
{
    zend_string *address = NULL;
    HashTable *options = NULL;
    nethernet_endpoint_query_config config;
    const php_nethernet_option_group group = {php_nethernet_query_options,
                                              PHP_NETHERNET_COUNT(php_nethernet_query_options), &config};

    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_PATH_STR(address)
    Z_PARAM_OPTIONAL
    Z_PARAM_ARRAY_HT(options)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL || !php_nethernet_may_wait()) {
        RETURN_THROWS();
    }

    nethernet_endpoint_query_config_init(&config);

    if (nethernet_address_parse(ZSTR_VAL(address), &config.server_address) != NETHERNET_STATUS_OK) {
        zend_argument_value_error(1, "must be an address such as \"203.0.113.7:19132\"");
        RETURN_THROWS();
    }

    config.host = ZSTR_VAL(address);

    if (!php_nethernet_options_read(options, 2, &group, 1)) {
        RETURN_THROWS();
    }

    php_nethernet_link *const link = php_nethernet_link_create(core, PHP_NETHERNET_LINK_OPERATION);

    array_init(&link->result);
    php_nethernet_operation_finish(core, link,
                                   nethernet_endpoint_query(core->runtime, &config, php_nethernet_query_on_answer,
                                                            link), return_value);
}
