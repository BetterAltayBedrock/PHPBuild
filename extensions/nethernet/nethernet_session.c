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
 * @file nethernet_session.c
 * @brief Sessions: the callbacks of libnethernet and the methods of Session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "Zend/zend_enum.h"
#include "nethernet_keys.h"

/* Most bytes a session keeps for a script that does not read them; past it the session is closed. */
#define NETHERNET_UNREAD_LIMIT ((size_t)64U * 1024U * 1024U)

static void php_nethernet_session_on_open(nethernet_session *session, void *user)
{
    php_nethernet_link *const link = user;
    php_nethernet_link *const parent = link->parent;

    /* A dial cannot be cancelled, so it may open for nobody: its object is gone, or the runtime is going. */
    if (link->core->dying || (link->object == NULL && link->pending == NULL)) {
        if (link->core->runtime != NULL) {
            nethernet_session_close(session);
        }

        return;
    }

    nethernet_session_retain(session);
    link->session = session;
    link->form = (int)nethernet_session_form(session);
    link->open = true;
    link->writable = true;

    if (parent == NULL) {
        php_nethernet_wake(link->core, &link->opener);

        return;
    }

    /* Nobody is left to accept the session of a listener whose object is gone. */
    if (parent->object == NULL) {
        zend_object *const unwanted = link->pending;

        link->pending = NULL;

        if (unwanted != NULL) {
            OBJ_RELEASE(unwanted);
        }

        return;
    }

    /* The reference of the pending object moves to the accept queue of its listener. */
    if (parent->accepted_count == parent->accepted_capacity) {
        parent->accepted_capacity = parent->accepted_capacity != 0 ? parent->accepted_capacity * 2 : 8;
        parent->accepted = safe_erealloc(parent->accepted, parent->accepted_capacity, sizeof(zend_object *), 0);
    }

    parent->accepted[parent->accepted_count++] = link->pending;
    link->pending = NULL;
    php_nethernet_wake(parent->core, &parent->reader);
}

static void php_nethernet_session_on_message(nethernet_session *session, const nethernet_channel channel,
                                             const uint8_t *data, const size_t size, void *user)
{
    php_nethernet_link *const link = user;

    if (link->core->dying || (link->object == NULL && link->pending == NULL)) {
        return;
    }

    if (link->message_bytes + size > NETHERNET_UNREAD_LIMIT) {
        nethernet_session_close(session);

        return;
    }

    if (link->message_head + link->message_count == link->message_capacity) {
        if (link->message_head != 0) {
            memmove(link->messages, link->messages + link->message_head,
                    link->message_count * sizeof(php_nethernet_message));
            link->message_head = 0;
        } else {
            link->message_capacity = link->message_capacity != 0 ? link->message_capacity * 2 : 16;
            link->messages = safe_erealloc(link->messages, link->message_capacity, sizeof(php_nethernet_message), 0);
        }
    }

    link->messages[link->message_head + link->message_count++] = (php_nethernet_message){
        .data = zend_string_init((const char *)data, size, false),
        .channel = (int)channel,
    };
    link->message_bytes += size;
    php_nethernet_wake(link->core, &link->reader);
}

static void php_nethernet_session_on_writable(nethernet_session *session, void *user)
{
    php_nethernet_link *const link = user;

    (void)session;
    link->writable = true;
    php_nethernet_wake(link->core, &link->writer);
}

static void php_nethernet_session_on_closed(nethernet_session *session, const nethernet_close_reason reason, void *user)
{
    php_nethernet_link *const link = user;

    link->open = false;
    link->closed = true;
    link->close_reason = (int)reason;

    if (link->session != NULL) {
        nethernet_session_release(link->session);
        link->session = NULL;
    }

    php_nethernet_wake(link->core, &link->reader);
    php_nethernet_wake(link->core, &link->writer);
    php_nethernet_wake(link->core, &link->opener);

    /* A session that never opened was never handed to the script: its object goes with it. */
    if (link->pending != NULL && link->parent != NULL) {
        zend_object *const pending = link->pending;

        link->pending = NULL;
        OBJ_RELEASE(pending);

        return;
    }

    php_nethernet_link_settle(link);
}

nethernet_session_events php_nethernet_session_events_for(php_nethernet_link *link)
{
    return (nethernet_session_events){
        .on_open = php_nethernet_session_on_open,
        .on_message = php_nethernet_session_on_message,
        .on_writable = php_nethernet_session_on_writable,
        .on_closed = php_nethernet_session_on_closed,
        .user = link,
    };
}

/* Creates a Session object over a new link; the link holds the object until the session opens or fails. */
php_nethernet_link *php_nethernet_session_link_create(php_nethernet_core *core, php_nethernet_link *parent)
{
    php_nethernet_link *const link = php_nethernet_link_create(core, PHP_NETHERNET_LINK_SESSION);
    zval object;

    object_init_ex(&object, php_nethernet_ce_session);
    php_nethernet_object_from(Z_OBJ(object))->link = link;
    link->object = Z_OBJ(object);
    link->pending = Z_OBJ(object);
    link->parent = parent;

    return link;
}

PHP_METHOD(BetterAltay_Nethernet_Session, __construct)
{
    ZEND_PARSE_PARAMETERS_NONE();
}

/* Writes the channel of a message to the variable the script passed for it. */
static void php_nethernet_channel_assign(zval *variable, const int channel)
{
    zend_object *const enum_case = php_nethernet_enum_case(php_nethernet_ce_message_channel, channel);
    const zval *const current = Z_REFVAL_P(variable);

    /* A loop passes the same variable for every message, and nearly all come on the same channel. */
    if (Z_TYPE_P(current) != IS_OBJECT || Z_OBJ_P(current) != enum_case) {
        zval value;

        ZVAL_OBJ_COPY(&value, enum_case);
        ZEND_TRY_ASSIGN_REF_TMP(variable, &value);
    }
}

PHP_METHOD(BetterAltay_Nethernet_Session, receive)
{
    zval *channel = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 1)
    Z_PARAM_OPTIONAL
    Z_PARAM_ZVAL(channel)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    while (link->message_count == 0 && !link->closed) {
        if (!php_nethernet_await(link->core, &link->reader)) {
            RETURN_THROWS();
        }
    }

    if (link->message_count == 0) {
        RETURN_NULL();
    }

    const php_nethernet_message message = link->messages[link->message_head++];

    link->message_count--;
    link->message_bytes -= ZSTR_LEN(message.data);

    if (link->message_count == 0) {
        link->message_head = 0;
    }

    if (channel != NULL) {
        php_nethernet_channel_assign(channel, message.channel);
    }

    RETURN_STR(message.data);
}

PHP_METHOD(BetterAltay_Nethernet_Session, send)
{
    zend_string *message = NULL;
    int channel = PHP_NETHERNET_CASE_ID(NETHERNET_CHANNEL_RELIABLE);

    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_STR(message)
    Z_PARAM_OPTIONAL
    Z_PARAM_ENUM(channel, php_nethernet_ce_message_channel)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->session == NULL || !link->open) {
        php_nethernet_throw(NETHERNET_STATUS_CLOSED);
        RETURN_THROWS();
    }

    const nethernet_status status =
        nethernet_session_send(link->session, (nethernet_channel)PHP_NETHERNET_CASE_VALUE(channel), ZSTR_VAL(message),
                               ZSTR_LEN(message));

    if (status == NETHERNET_STATUS_WOULD_BLOCK) {
        link->writable = false;
        RETURN_FALSE;
    }

    if (status != NETHERNET_STATUS_OK) {
        php_nethernet_throw(status);
        RETURN_THROWS();
    }

    RETURN_TRUE;
}

PHP_METHOD(BetterAltay_Nethernet_Session, drain)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    while (!link->writable && link->open) {
        if (!php_nethernet_await(link->core, &link->writer)) {
            RETURN_THROWS();
        }
    }

    RETURN_BOOL(link->open);
}

PHP_METHOD(BetterAltay_Nethernet_Session, close)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->session != NULL) {
        nethernet_session_close(link->session);
    }
}

PHP_METHOD(BetterAltay_Nethernet_Session, isOpen)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    RETURN_BOOL(link->open);
}

PHP_METHOD(BetterAltay_Nethernet_Session, closeReason)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->close_reason < 0) {
        RETURN_NULL();
    }

    RETURN_OBJ_COPY(php_nethernet_enum_case(php_nethernet_ce_close_reason, link->close_reason));
}

PHP_METHOD(BetterAltay_Nethernet_Session, form)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    RETURN_OBJ_COPY(php_nethernet_enum_case(php_nethernet_ce_signaling_form, link->form));
}

PHP_METHOD(BetterAltay_Nethernet_Session, remoteAddress)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->session == NULL) {
        RETURN_EMPTY_STRING();
    }

    const nethernet_address address = nethernet_session_remote_address(link->session);

    php_nethernet_format_address(&address, return_value);
}

PHP_METHOD(BetterAltay_Nethernet_Session, networkId)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    const char *const network_id = link->session != NULL ? nethernet_session_network_id(link->session) : NULL;

    RETURN_STRING(network_id != NULL ? network_id : "");
}

PHP_METHOD(BetterAltay_Nethernet_Session, playerClaims)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->claims == NULL) {
        RETURN_NULL();
    }

    RETURN_STR_COPY(link->claims);
}

PHP_METHOD(BetterAltay_Nethernet_Session, isPlayerVerified)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    RETURN_BOOL(link->verified);
}

PHP_METHOD(BetterAltay_Nethernet_Session, metrics)
{
    nethernet_session_metrics metrics = {0};

    ZEND_PARSE_PARAMETERS_NONE();

    const php_nethernet_link *const link = php_nethernet_link_of(ZEND_THIS);

    if (link == NULL) {
        RETURN_THROWS();
    }

    if (link->session != NULL) {
        nethernet_session_read_metrics(link->session, &metrics);
    }

    array_init(return_value);
    add_assoc_long(return_value, NETHERNET_KEY_ROUND_TRIP_MS, (zend_long)metrics.round_trip_ms);
    add_assoc_long(return_value, NETHERNET_KEY_SEND_QUEUE_BYTES, (zend_long)metrics.send_queue_bytes);
    add_assoc_long(return_value, NETHERNET_KEY_MESSAGES_RECEIVED, (zend_long)metrics.messages_received);
    add_assoc_long(return_value, NETHERNET_KEY_MESSAGES_SENT, (zend_long)metrics.messages_sent);
    add_assoc_long(return_value, NETHERNET_KEY_BYTES_RECEIVED, (zend_long)metrics.bytes_received);
    add_assoc_long(return_value, NETHERNET_KEY_BYTES_SENT, (zend_long)metrics.bytes_sent);
}
