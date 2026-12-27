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
 * @file nethernet_watch.c
 * @brief Streams of the script watched by the runtime, so another event loop can be driven by
 * BetterAltay\Nethernet\Runtime. @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "main/php_network.h"
#include "main/php_streams.h"

/** @brief Most watches of one runtime; far above the descriptors a process may hold. */
#define NETHERNET_WATCH_LIMIT (1U << 20)

/* Notes the conditions a watch reported; the script reads them when the round returns. */
static void php_nethernet_watch_ready(nethernet_watch *watch, const uint32_t ready, void *user)
{
    php_nethernet_watch *const entry = user;
    php_nethernet_watch_set *const set = &entry->core->watches;

    (void)watch;

    if (entry->ready == 0) {
        if (set->ready_count == set->capacity) {
            return;
        }

        set->ready[set->ready_count++] = entry->id;
    }

    entry->ready |= ready & (NETHERNET_WATCH_READABLE | NETHERNET_WATCH_WRITABLE);
}

/* Returns the watch of an identifier, or NULL after throwing. */
static php_nethernet_watch *php_nethernet_watch_find(php_nethernet_core *core, const zend_long id,
                                                     const uint32_t argument)
{
    if (id < 1 || (zend_ulong)id > core->watches.capacity || core->watches.slots[id - 1] == NULL) {
        zend_argument_value_error(argument, "is not a watch of this runtime");

        return NULL;
    }

    return core->watches.slots[id - 1];
}

static void php_nethernet_watch_free(php_nethernet_watch *entry)
{
    nethernet_watch_destroy(entry->watch);
    zval_ptr_dtor(&entry->stream);
    efree(entry);
}

void php_nethernet_watches_sweep(php_nethernet_core *core)
{
    const php_nethernet_watch_set *const set = &core->watches;

    if (set->count == 0) {
        return;
    }

    /* The identifier stays taken until cancelWatch(), so that a late call does not reach the watch of another. */
    for (uint32_t index = 0; index < set->capacity; index++) {
        php_nethernet_watch *const entry = set->slots[index];

        if (entry != NULL && entry->watch != NULL && Z_RES(entry->stream)->type < 0) {
            nethernet_watch_destroy(entry->watch);
            entry->watch = NULL;
            entry->ready = 0;
        }
    }
}

/* Makes room for one more watch. The ready list has a slot for every watch, so a report never needs memory. */
static bool php_nethernet_watch_room(php_nethernet_watch_set *set)
{
    if (set->count < set->capacity) {
        return true;
    }

    if (set->capacity >= NETHERNET_WATCH_LIMIT) {
        return false;
    }

    const uint32_t capacity = set->capacity != 0 ? set->capacity * 2U : 16U;

    set->slots = safe_erealloc(set->slots, capacity, sizeof(php_nethernet_watch *), 0);
    set->ready = safe_erealloc(set->ready, capacity, sizeof(uint32_t), 0);
    memset(set->slots + set->capacity, 0, (capacity - set->capacity) * sizeof(php_nethernet_watch *));
    set->capacity = capacity;

    return true;
}

void php_nethernet_watches_take(php_nethernet_core *core, zval *out)
{
    php_nethernet_watch_set *const set = &core->watches;

    php_nethernet_watches_sweep(core);
    array_init_size(out, set->ready_count);

    for (uint32_t index = 0; index < set->ready_count; index++) {
        const uint32_t id = set->ready[index];
        php_nethernet_watch *const entry = set->slots[id - 1];

        /* A watch cancelled after it reported is gone from the slots. */
        if (entry != NULL && entry->ready != 0) {
            add_index_long(out, (zend_ulong)id, (zend_long)entry->ready);
            entry->ready = 0;
        }
    }

    set->ready_count = 0;
}

void php_nethernet_watches_shutdown(php_nethernet_core *core)
{
    php_nethernet_watch_set *const set = &core->watches;

    for (uint32_t index = 0; index < set->capacity; index++) {
        if (set->slots[index] != NULL) {
            php_nethernet_watch_free(set->slots[index]);
            set->slots[index] = NULL;
        }
    }

    if (set->slots != NULL) {
        efree(set->slots);
    }

    if (set->ready != NULL) {
        efree(set->ready);
    }

    memset(set, 0, sizeof(*set));
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, watch)
{
    zval *stream_value = NULL;
    php_stream *stream = NULL;
    php_socket_t handle = SOCK_ERR;
    nethernet_watch *watch = NULL;

    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_RESOURCE(stream_value)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    php_stream_from_zval_no_verify(stream, stream_value);

    if (stream == NULL) {
        RETURN_THROWS();
    }

    /* The descriptor stream_select() would wait on: the socket, or the descriptor of a pipe or a file. */
    if (php_stream_cast(stream, PHP_STREAM_AS_FD_FOR_SELECT | PHP_STREAM_CAST_INTERNAL, (void **)&handle, 0) !=
            SUCCESS ||
        handle == SOCK_ERR) {
        zend_argument_value_error(1, "must be a stream that can be selected");
        RETURN_THROWS();
    }

    php_nethernet_watch_set *const set = &core->watches;

    php_nethernet_watches_sweep(core);

    if (!php_nethernet_watch_room(set)) {
        php_nethernet_throw(NETHERNET_STATUS_LIMIT_REACHED);
        RETURN_THROWS();
    }

    uint32_t slot = 0;

    while (set->slots[slot] != NULL) {
        slot++;
    }

    php_nethernet_watch *const entry = ecalloc(1, sizeof(php_nethernet_watch));

    entry->core = core;
    entry->id = slot + 1U;

    const nethernet_status status =
        nethernet_watch_create(core->runtime, (nethernet_os_handle)handle, php_nethernet_watch_ready, entry, &watch);

    if (status != NETHERNET_STATUS_OK) {
        efree(entry);
        php_nethernet_throw(status);
        RETURN_THROWS();
    }

    entry->watch = watch;
    ZVAL_COPY(&entry->stream, stream_value);
    set->slots[slot] = entry;
    set->count++;
    RETURN_LONG((zend_long)entry->id);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, setWatchInterest)
{
    zend_long id = 0;
    zend_long interest = 0;

    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(id)
    Z_PARAM_LONG(interest)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    php_nethernet_watch *const entry = php_nethernet_watch_find(core, id, 1);

    if (entry == NULL) {
        RETURN_THROWS();
    }

    if ((interest & ~(zend_long)(NETHERNET_WATCH_READABLE | NETHERNET_WATCH_WRITABLE)) != 0) {
        zend_argument_value_error(2, "must be a combination of WATCH_READABLE and WATCH_WRITABLE");
        RETURN_THROWS();
    }

    php_nethernet_watches_sweep(core);

    /* An event loop pauses its watches after the stream was closed as well as before. */
    if (entry->watch == NULL) {
        if (interest != 0) {
            zend_argument_value_error(1, "is a watch whose stream was closed");
        }

        return;
    }

    const nethernet_status status = nethernet_watch_set(entry->watch, (uint32_t)interest);

    if (status != NETHERNET_STATUS_OK) {
        php_nethernet_throw(status);
        RETURN_THROWS();
    }

    /* What the watch reported for a condition it no longer wants is not handed out. */
    entry->ready &= (uint32_t)interest;
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, cancelWatch)
{
    zend_long id = 0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_LONG(id)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    php_nethernet_watch *const entry = php_nethernet_watch_find(core, id, 1);

    if (entry == NULL) {
        RETURN_THROWS();
    }

    php_nethernet_watches_sweep(core);
    core->watches.slots[id - 1] = NULL;
    core->watches.count--;
    php_nethernet_watch_free(entry);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, wake)
{
    ZEND_PARSE_PARAMETERS_NONE();

    const php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    nethernet_runtime_wake(core->runtime);
}
