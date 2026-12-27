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
 * @file nethernet_link.c
 * @brief Links: what a listener, a session, an Xbox account or an operation keeps for as long as libnethernet may call
 *        back, and the handlers of the PHP objects that hold them.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

php_nethernet_link *php_nethernet_link_create(php_nethernet_core *core, const php_nethernet_link_kind kind)
{
    php_nethernet_link *const link = ecalloc(1, sizeof(php_nethernet_link));

    php_nethernet_watches_sweep(core);
    link->kind = kind;
    link->core = core;
    link->next = core->links;
    link->close_reason = -1;
    ZVAL_UNDEF(&link->announcement);
    ZVAL_UNDEF(&link->xbox);
    ZVAL_UNDEF(&link->filter);
    ZVAL_UNDEF(&link->trust);
    ZVAL_UNDEF(&link->profile);
    ZVAL_UNDEF(&link->on_device_code);
    ZVAL_UNDEF(&link->on_refresh_token);
    ZVAL_UNDEF(&link->on_signed_out);
    ZVAL_UNDEF(&link->result);

    if (core->links != NULL) {
        core->links->previous = link;
    }

    core->links = link;
    core->references++;

    return link;
}

static void php_nethernet_link_drop_messages(php_nethernet_link *link)
{
    for (size_t index = 0; index < link->message_count; index++) {
        zend_string_release(link->messages[link->message_head + index].data);
    }

    if (link->messages != NULL) {
        efree(link->messages);
    }

    link->messages = NULL;
    link->message_head = 0;
    link->message_count = 0;
    link->message_capacity = 0;
    link->message_bytes = 0;
}

/* Frees a link. Only when libnethernet can no longer call back into it: after its close, or with the runtime gone. */
void php_nethernet_link_free(php_nethernet_link *link)
{
    php_nethernet_core *const core = link->core;

    if (link->previous != NULL) {
        link->previous->next = link->next;
    } else {
        core->links = link->next;
    }

    if (link->next != NULL) {
        link->next->previous = link->previous;
    }

    for (size_t index = 0; index < link->accepted_count; index++) {
        OBJ_RELEASE(link->accepted[index]);
    }

    if (link->accepted != NULL) {
        efree(link->accepted);
    }

    if (link->pending != NULL) {
        zend_object *const pending = link->pending;

        link->pending = NULL;
        OBJ_RELEASE(pending);
    }

    if (link->claims != NULL) {
        zend_string_release(link->claims);
    }

    php_nethernet_link_drop_messages(link);
    php_nethernet_waiter_drop(&link->reader);
    php_nethernet_waiter_drop(&link->writer);
    php_nethernet_waiter_drop(&link->opener);
    zval_ptr_dtor(&link->announcement);
    zval_ptr_dtor(&link->xbox);
    zval_ptr_dtor(&link->filter);
    zval_ptr_dtor(&link->trust);
    zval_ptr_dtor(&link->profile);
    zval_ptr_dtor(&link->on_device_code);
    zval_ptr_dtor(&link->on_refresh_token);
    zval_ptr_dtor(&link->on_signed_out);
    zval_ptr_dtor(&link->result);
    efree(link);
    php_nethernet_core_release(core);
}

/* Frees a link that libnethernet is done with, once the PHP object is gone too. */
void php_nethernet_link_settle(php_nethernet_link *link)
{
    if (link->closed && link->object == NULL && link->pending == NULL && link->holds == 0) {
        php_nethernet_link_free(link);
    }
}

/* Asks libnethernet to close what a link stands for; the close is reported later. */
void php_nethernet_link_close(php_nethernet_link *link)
{
    if (link->listener != NULL) {
        nethernet_listener_close(link->listener);
    } else if (link->session != NULL) {
        nethernet_session_close(link->session);
    } else if (link->account != NULL) {
        nethernet_xbox_account_close(link->account);
    }
}

/* Lets go of the PHP values a link holds for its object. The collector counts them as owned by the object, so
 * they go with it even while the link waits for libnethernet to report its close. */
static void php_nethernet_link_release_values(php_nethernet_link *link)
{
    zval *const values[] = {
        &link->announcement,   &link->xbox,           &link->filter,        &link->trust,
        &link->on_device_code, &link->on_refresh_token, &link->on_signed_out,
    };
    zend_object **const accepted = link->accepted;
    const size_t accepted_count = link->accepted_count;

    link->accepted = NULL;
    link->accepted_count = 0;
    link->accepted_capacity = 0;

    for (size_t index = 0; index < PHP_NETHERNET_COUNT(values); index++) {
        zval released;

        ZVAL_COPY_VALUE(&released, values[index]);
        ZVAL_UNDEF(values[index]);
        zval_ptr_dtor(&released);
    }

    for (size_t index = 0; index < accepted_count; index++) {
        OBJ_RELEASE(accepted[index]);
    }

    if (accepted != NULL) {
        efree(accepted);
    }

    /* A Fiber that waits on an object nobody holds can only be garbage with it. */
    php_nethernet_waiter_drop(&link->reader);
    php_nethernet_waiter_drop(&link->writer);
    php_nethernet_waiter_drop(&link->opener);
}

HashTable *php_nethernet_link_get_gc(zend_object *std, zval **table, int *count)
{
    const php_nethernet_link *const link = php_nethernet_object_from(std)->link;
    zend_get_gc_buffer *const buffer = zend_get_gc_buffer_create();

    if (link != NULL) {
        zend_get_gc_buffer_add_zval(buffer, (zval *)&link->xbox);
        zend_get_gc_buffer_add_zval(buffer, (zval *)&link->filter);
        zend_get_gc_buffer_add_zval(buffer, (zval *)&link->trust);
        zend_get_gc_buffer_add_zval(buffer, (zval *)&link->on_device_code);
        zend_get_gc_buffer_add_zval(buffer, (zval *)&link->on_refresh_token);
        zend_get_gc_buffer_add_zval(buffer, (zval *)&link->on_signed_out);

        for (size_t index = 0; index < link->accepted_count; index++) {
            zend_get_gc_buffer_add_obj(buffer, link->accepted[index]);
        }

        php_nethernet_waiter_gc(buffer, &link->reader);
        php_nethernet_waiter_gc(buffer, &link->writer);
    }

    zend_get_gc_buffer_use(buffer, table, count);

    return zend_std_get_properties(std);
}

void php_nethernet_link_object_free(zend_object *std)
{
    php_nethernet_object *const object = php_nethernet_object_from(std);
    php_nethernet_link *const link = object->link;

    if (link != NULL) {
        object->link = NULL;
        link->object = NULL;

        if (link->pending == std) {
            link->pending = NULL;
        }

        /* The close of a session that is already dead is reported at once, and that report would free the link. */
        link->holds++;
        php_nethernet_link_drop_messages(link);
        php_nethernet_link_close(link);
        php_nethernet_link_release_values(link);
        link->holds--;
        php_nethernet_link_settle(link);
    }

    zend_object_std_dtor(std);
}
