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
 * @file nethernet_options.c
 * @brief Options arrays of the extension: the reader that checks every key against tables, the readers of each type
 *        of value, and the tables that several methods share.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "Zend/zend_enum.h"

#include "nethernet_keys.h"

/* Names an option in messages, with the options it is inside of: "limits.closeTimeoutMs". */
#define PHP_NETHERNET_OPTION_PATH "%s%s"
#define PHP_NETHERNET_OPTION_NAMES(place, name) (place)->path, name

/* ---- Errors ----------------------------------------------------------------------------------------- */

bool php_nethernet_option_type_error(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                     const char *expected, const zval *value)
{
    zend_argument_type_error(place->argument,
                             "has a \"" PHP_NETHERNET_OPTION_PATH "\" that must be of type %s, %s given",
                             PHP_NETHERNET_OPTION_NAMES(place, option->name), expected, zend_zval_value_name(value));

    return false;
}

/* Throws for a value of the right type that is not what the option takes. Returns false, for the reader to return. */
static bool php_nethernet_option_value_error(const php_nethernet_option *option,
                                             const php_nethernet_option_place *place, const char *expected)
{
    zend_argument_value_error(place->argument, "has a \"" PHP_NETHERNET_OPTION_PATH "\" that must be %s",
                              PHP_NETHERNET_OPTION_NAMES(place, option->name), expected);

    return false;
}

/* ---- The reader --------------------------------------------------------------------------------------- */

/* Finds the option of a key in the groups; NULL when none takes it. */
static const php_nethernet_option *php_nethernet_option_find(const php_nethernet_option_group *groups,
                                                             const size_t group_count, const zend_string *key,
                                                             void **out_field)
{
    for (size_t group = 0; group < group_count; group++) {
        for (size_t index = 0; index < groups[group].count; index++) {
            const php_nethernet_option *const option = &groups[group].options[index];

            if (zend_string_equals_cstr(key, option->name, strlen(option->name))) {
                *out_field = (char *)groups[group].base + option->offset;

                return option;
            }
        }
    }

    return NULL;
}

/* Reads an array against its groups. */
static bool php_nethernet_option_table_read(const HashTable *given, const php_nethernet_option_place *place,
                                            const php_nethernet_option_group *groups, const size_t group_count)
{
    zend_ulong number = 0;
    zend_string *key = NULL;
    zval *value = NULL;

    ZEND_HASH_FOREACH_KEY_VAL(given, number, key, value)
    {
        void *field = NULL;

        if (key == NULL) {
            zend_argument_value_error(place->argument, "has an unknown key " PHP_NETHERNET_OPTION_PATH ZEND_LONG_FMT,
                                      PHP_NETHERNET_OPTION_NAMES(place, ""), (zend_long)number);

            return false;
        }

        const php_nethernet_option *const option = php_nethernet_option_find(groups, group_count, key, &field);

        if (option == NULL) {
            zend_argument_value_error(place->argument, "has an unknown key \"" PHP_NETHERNET_OPTION_PATH "\"",
                                      PHP_NETHERNET_OPTION_NAMES(place, ZSTR_VAL(key)));

            return false;
        }

        ZVAL_DEREF(value);

        /* NULL stands for the default, so that a script can pass on a setting it does not have. */
        if (Z_TYPE_P(value) != IS_NULL && !option->read(option, place, value, field)) {
            return false;
        }
    }
    ZEND_HASH_FOREACH_END();

    return true;
}

bool php_nethernet_options_read(const HashTable *given, const uint32_t argument,
                                const php_nethernet_option_group *groups, const size_t group_count)
{
    const php_nethernet_option_place place = {.argument = argument};

    return given == NULL || php_nethernet_option_table_read(given, &place, groups, group_count);
}

/* ---- Readers of plain values --------------------------------------------------------------------------- */

/* Reads an integer and checks the range of the option. */
static bool php_nethernet_option_integer(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                         const zval *value, zend_long *out)
{
    if (Z_TYPE_P(value) != IS_LONG) {
        return php_nethernet_option_type_error(option, place, "int", value);
    }

    if (Z_LVAL_P(value) < option->minimum || Z_LVAL_P(value) > option->maximum) {
        zend_argument_value_error(place->argument, "has a \"" PHP_NETHERNET_OPTION_PATH "\" that must be between "
                                  ZEND_LONG_FMT " and " ZEND_LONG_FMT, PHP_NETHERNET_OPTION_NAMES(place, option->name),
                                  option->minimum, option->maximum);

        return false;
    }

    *out = Z_LVAL_P(value);

    return true;
}

bool php_nethernet_read_uint32(const php_nethernet_option *option, const php_nethernet_option_place *place,
                               const zval *value, void *field)
{
    zend_long number = 0;

    if (!php_nethernet_option_integer(option, place, value, &number)) {
        return false;
    }

    *(uint32_t *)field = (uint32_t)number;

    return true;
}

bool php_nethernet_read_int32(const php_nethernet_option *option, const php_nethernet_option_place *place,
                              const zval *value, void *field)
{
    zend_long number = 0;

    if (!php_nethernet_option_integer(option, place, value, &number)) {
        return false;
    }

    *(int32_t *)field = (int32_t)number;

    return true;
}

bool php_nethernet_read_bool(const php_nethernet_option *option, const php_nethernet_option_place *place,
                             const zval *value, void *field)
{
    if (Z_TYPE_P(value) != IS_TRUE && Z_TYPE_P(value) != IS_FALSE) {
        return php_nethernet_option_type_error(option, place, "bool", value);
    }

    *(bool *)field = Z_TYPE_P(value) == IS_TRUE;

    return true;
}

bool php_nethernet_read_text(const php_nethernet_option *option, const php_nethernet_option_place *place,
                             const zval *value, void *field)
{
    if (Z_TYPE_P(value) != IS_STRING) {
        return php_nethernet_option_type_error(option, place, "string", value);
    }

    /* libnethernet takes C strings, which would end at the null byte. */
    if (zend_str_has_nul_byte(Z_STR_P(value))) {
        return php_nethernet_option_value_error(option, place, "a string without null bytes");
    }

    *(const char **)field = Z_STRVAL_P(value);

    return true;
}

bool php_nethernet_read_address(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                const zval *value, void *field)
{
    if (Z_TYPE_P(value) != IS_STRING) {
        return php_nethernet_option_type_error(option, place, "string", value);
    }

    if (zend_str_has_nul_byte(Z_STR_P(value)) ||
        nethernet_address_parse(Z_STRVAL_P(value), (nethernet_address *)field) != NETHERNET_STATUS_OK) {
        return php_nethernet_option_value_error(option, place, "an address such as \"0.0.0.0:19132\"");
    }

    return true;
}

bool php_nethernet_read_identity_key(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                     const zval *value, void *field)
{
    if (Z_TYPE_P(value) != IS_STRING) {
        return php_nethernet_option_type_error(option, place, "string", value);
    }

    if (Z_STRLEN_P(value) != NETHERNET_IDENTITY_KEY_SIZE) {
        return php_nethernet_option_value_error(option, place, "a key of generateIdentityKey()");
    }

    *(const uint8_t **)field = (const uint8_t *)Z_STRVAL_P(value);

    return true;
}

bool php_nethernet_read_callable(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                 const zval *value, void *field)
{
    if (!zend_is_callable((zval *)value, 0, NULL)) {
        return php_nethernet_option_type_error(option, place, "callable", value);
    }

    *(const zval **)field = value;

    return true;
}

bool php_nethernet_parse_network_id(const zend_string *text, uint64_t *out)
{
    uint64_t number = 0;

    if (ZSTR_LEN(text) == 0) {
        return false;
    }

    for (size_t index = 0; index < ZSTR_LEN(text); index++) {
        const char digit = ZSTR_VAL(text)[index];

        if (digit < '0' || digit > '9') {
            return false;
        }

        const uint64_t units = (uint64_t)(digit - '0');

        if (number > (UINT64_MAX - units) / 10U) {
            return false;
        }

        number = number * 10U + units;
    }

    *out = number;

    return true;
}

bool php_nethernet_read_network_id(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                   const zval *value, void *field)
{
    if (Z_TYPE_P(value) != IS_STRING && Z_TYPE_P(value) != IS_LONG) {
        return php_nethernet_option_type_error(option, place, "string|int", value);
    }

    if (Z_TYPE_P(value) == IS_LONG && Z_LVAL_P(value) >= 0) {
        *(uint64_t *)field = (uint64_t)Z_LVAL_P(value);

        return true;
    }

    if (Z_TYPE_P(value) == IS_LONG || !php_nethernet_parse_network_id(Z_STR_P(value), field)) {
        return php_nethernet_option_value_error(option, place, "an unsigned decimal number of 64 bits");
    }

    return true;
}

/* ---- Readers of enums ---------------------------------------------------------------------------------- */

/* Reads a case of an enum whose cases are numbered like the C enumeration it stands for. */
static bool php_nethernet_option_case(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                      const zval *value, const zend_class_entry *type, int *out)
{
    if (Z_TYPE_P(value) != IS_OBJECT || Z_OBJCE_P(value) != type) {
        return php_nethernet_option_type_error(option, place, ZSTR_VAL(type->name), value);
    }

    *out = PHP_NETHERNET_CASE_VALUE(zend_enum_fetch_case_id(Z_OBJ_P(value)));

    return true;
}

bool php_nethernet_read_xbox_joinability(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                         const zval *value, void *field)
{
    int number = 0;

    if (!php_nethernet_option_case(option, place, value, php_nethernet_ce_xbox_joinability, &number)) {
        return false;
    }

    *(nethernet_xbox_joinability *)field = (nethernet_xbox_joinability)number;

    return true;
}

bool php_nethernet_read_xbox_signaling(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                       const zval *value, void *field)
{
    int number = 0;

    if (!php_nethernet_option_case(option, place, value, php_nethernet_ce_xbox_signaling, &number)) {
        return false;
    }

    *(nethernet_xbox_signaling_protocol *)field = (nethernet_xbox_signaling_protocol)number;

    return true;
}

/* ---- Readers of arrays --------------------------------------------------------------------------------- */

/* Returns the place of what an option holds. */
static php_nethernet_option_place php_nethernet_option_inside(const php_nethernet_option_place *place,
                                                              const char *name)
{
    php_nethernet_option_place inside = {.argument = place->argument};

    snprintf(inside.path, sizeof(inside.path), "%s%s.", place->path, name);

    return inside;
}

bool php_nethernet_option_nested(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                 const zval *value, const php_nethernet_option *options, const size_t count, void *base)
{
    const php_nethernet_option_group group = {.options = options, .count = count, .base = base};
    const php_nethernet_option_place inside = php_nethernet_option_inside(place, option->name);

    if (Z_TYPE_P(value) != IS_ARRAY) {
        return php_nethernet_option_type_error(option, place, "array", value);
    }

    return php_nethernet_option_table_read(Z_ARRVAL_P(value), &inside, &group, 1);
}

/* Reads an array of at most @p limit elements, all with the same reader, into elements of @p size bytes. */
static bool php_nethernet_option_list(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                      const zval *value, const php_nethernet_option_reader read, const uint32_t limit,
                                      void *elements, const size_t size, size_t *count)
{
    if (Z_TYPE_P(value) != IS_ARRAY) {
        return php_nethernet_option_type_error(option, place, "array", value);
    }

    if (zend_hash_num_elements(Z_ARRVAL_P(value)) > limit) {
        zend_argument_value_error(place->argument, "has a \"" PHP_NETHERNET_OPTION_PATH "\" that must have at most %u "
                                  "elements", PHP_NETHERNET_OPTION_NAMES(place, option->name), (unsigned)limit);

        return false;
    }

    const php_nethernet_option_place inside = php_nethernet_option_inside(place, option->name);
    zval *entry = NULL;

    ZEND_HASH_FOREACH_VAL(Z_ARRVAL_P(value), entry)
    {
        char position[MAX_LENGTH_OF_LONG];
        const php_nethernet_option element = {.name = position, .read = read};

        snprintf(position, sizeof(position), "%u", (unsigned)*count);
        ZVAL_DEREF(entry);

        if (!read(&element, &inside, entry, (char *)elements + *count * size)) {
            return false;
        }

        (*count)++;
    }
    ZEND_HASH_FOREACH_END();

    return true;
}

bool php_nethernet_read_address_list(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                     const zval *value, void *field)
{
    php_nethernet_address_list *const list = field;

    return php_nethernet_option_list(option, place, value, php_nethernet_read_address, PHP_NETHERNET_LIST_LIMIT,
                                     list->addresses, sizeof(list->addresses[0]), &list->count);
}

bool php_nethernet_read_text_list(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                  const zval *value, void *field)
{
    php_nethernet_text_list *const list = field;

    return php_nethernet_option_list(option, place, value, php_nethernet_read_text, PHP_NETHERNET_LIST_LIMIT,
                                     (void *)list->texts, sizeof(list->texts[0]), &list->count);
}

static const php_nethernet_option php_nethernet_turn_server_options[] = {
    {NETHERNET_KEY_URL, php_nethernet_read_text, offsetof(nethernet_turn_server, url), 0, 0},
    {NETHERNET_KEY_USERNAME, php_nethernet_read_text, offsetof(nethernet_turn_server, username), 0, 0},
    {NETHERNET_KEY_PASSWORD, php_nethernet_read_text, offsetof(nethernet_turn_server, password), 0, 0},
    {NETHERNET_KEY_TRUST_ANCHORS, php_nethernet_read_text, offsetof(nethernet_turn_server, trust_anchors_pem), 0, 0},
};

/* A TURN server into a nethernet_turn_server. */
static bool php_nethernet_read_turn_server(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                           const zval *value, void *field)
{
    nethernet_turn_server *const server = field;

    if (!php_nethernet_option_nested(option, place, value, php_nethernet_turn_server_options,
                                     PHP_NETHERNET_COUNT(php_nethernet_turn_server_options), server)) {
        return false;
    }

    if (server->url == NULL) {
        return php_nethernet_option_value_error(option, place, "an array that has a \"" NETHERNET_KEY_URL "\"");
    }

    return true;
}

bool php_nethernet_read_turn_servers(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                     const zval *value, void *field)
{
    php_nethernet_turn_list *const list = field;

    return php_nethernet_option_list(option, place, value, php_nethernet_read_turn_server, NETHERNET_TURN_SERVER_LIMIT,
                                     list->servers, sizeof(list->servers[0]), &list->count);
}

static const php_nethernet_option php_nethernet_limit_options[] = {
    {NETHERNET_KEY_HANDSHAKE_TIMEOUT_MS, php_nethernet_read_uint32,
     offsetof(nethernet_session_limits, handshake_timeout_ms), 0, UINT32_MAX},
    {NETHERNET_KEY_CLOSE_TIMEOUT_MS, php_nethernet_read_uint32, offsetof(nethernet_session_limits, close_timeout_ms), 0,
     UINT32_MAX},
    {NETHERNET_KEY_SEND_QUEUE_BYTES, php_nethernet_read_uint32,
     offsetof(nethernet_session_limits, send_queue_limit_bytes), 0, UINT32_MAX},
    {NETHERNET_KEY_RECEIVE_WINDOW_BYTES, php_nethernet_read_uint32,
     offsetof(nethernet_session_limits, receive_window_bytes), 0, UINT32_MAX},
    {NETHERNET_KEY_RECEIVE_MESSAGE_BYTES, php_nethernet_read_uint32,
     offsetof(nethernet_session_limits, receive_message_limit_bytes), 0, UINT32_MAX},
    {NETHERNET_KEY_MAX_MESSAGE_BYTES, php_nethernet_read_uint32, offsetof(nethernet_session_limits, max_message_size),
     0, UINT32_MAX},
};

bool php_nethernet_read_limits(const php_nethernet_option *option, const php_nethernet_option_place *place,
                               const zval *value, void *field)
{
    return php_nethernet_option_nested(option, place, value, php_nethernet_limit_options,
                                       PHP_NETHERNET_COUNT(php_nethernet_limit_options), field);
}

/* ---- Announcements ------------------------------------------------------------------------------------- */

static const php_nethernet_option php_nethernet_announcement_options[] = {
    {NETHERNET_KEY_NAME, php_nethernet_read_text, offsetof(nethernet_announcement, name), 0, 0},
    {NETHERNET_KEY_LEVEL, php_nethernet_read_text, offsetof(nethernet_announcement, level), 0, 0},
    {NETHERNET_KEY_VERSION, php_nethernet_read_text, offsetof(nethernet_announcement, version), 0, 0},
    {NETHERNET_KEY_PROTOCOL, php_nethernet_read_int32, offsetof(nethernet_announcement, protocol), 0, INT32_MAX},
    {NETHERNET_KEY_PLAYERS, php_nethernet_read_int32, offsetof(nethernet_announcement, players), 0, INT32_MAX},
    {NETHERNET_KEY_MAX_PLAYERS, php_nethernet_read_int32, offsetof(nethernet_announcement, max_players), 0, INT32_MAX},
    {NETHERNET_KEY_GAME_TYPE, php_nethernet_read_int32, offsetof(nethernet_announcement, game_type), 0, INT32_MAX},
};

php_nethernet_option_group php_nethernet_announcement_group(nethernet_announcement *out)
{
    return (php_nethernet_option_group){
        .options = php_nethernet_announcement_options,
        .count = PHP_NETHERNET_COUNT(php_nethernet_announcement_options),
        .base = out,
    };
}

void php_nethernet_announcement_pick(const HashTable *given, zval *out)
{
    array_init(out);

    for (size_t index = 0; index < PHP_NETHERNET_COUNT(php_nethernet_announcement_options); index++) {
        const char *const name = php_nethernet_announcement_options[index].name;
        zval *const value = zend_hash_str_find_deref(given, name, strlen(name));

        if (value != NULL) {
            Z_TRY_ADDREF_P(value);
            zend_hash_str_update(Z_ARRVAL_P(out), name, strlen(name), value);
        }
    }
}
