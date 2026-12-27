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
 * @file nethernet_log.c
 * @brief The logger of a BetterAltay\Nethernet\Runtime: libnethernet writes records during a round and the script gets
 * them after it.
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

/* Arguments of the callable: level, category, message and fields. */
#define NETHERNET_LOG_ARGUMENTS 4

typedef struct php_nethernet_log_record {
    zval arguments[NETHERNET_LOG_ARGUMENTS];
} php_nethernet_log_record;

struct php_nethernet_log {
    nethernet_log_logger logger;
    zval callable;
    php_nethernet_log_record *records; /**< Waiting for the end of the round. */
    size_t count;
    size_t capacity;
};

static void php_nethernet_log_text(zval *out, const nethernet_log_text text)
{
    ZVAL_STRINGL(out, text.data != NULL ? text.data : "", nethernet_log_text_size(text));
}

static void php_nethernet_log_fields(zval *out, const nethernet_log_entry *entry)
{
    array_init_size(out, (uint32_t)entry->field_count);

    for (size_t index = 0; index < entry->field_count; index++) {
        const nethernet_log_field *const field = &entry->fields[index];
        zval value;

        switch (field->type) {
            case NETHERNET_LOG_FIELD_TYPE_INTEGER:
                ZVAL_LONG(&value, (zend_long)field->value.integer);
                break;
            case NETHERNET_LOG_FIELD_TYPE_UNSIGNED:
                ZVAL_LONG(&value, (zend_long)field->value.unsigned_integer);
                break;
            case NETHERNET_LOG_FIELD_TYPE_REAL:
                ZVAL_DOUBLE(&value, field->value.real);
                break;
            case NETHERNET_LOG_FIELD_TYPE_BOOLEAN:
                ZVAL_BOOL(&value, field->value.boolean);
                break;
            case NETHERNET_LOG_FIELD_TYPE_TEXT:
            default:
                php_nethernet_log_text(&value, field->value.text);
                break;
        }

        zend_hash_str_update(Z_ARRVAL_P(out), field->key.data, nethernet_log_text_size(field->key), &value);
    }
}

/* The script must not run here, in the middle of the work of libnethernet, so the record waits. */
static void php_nethernet_log_write(void *user, const nethernet_log_category *category,
                                    const nethernet_log_entry *entry)
{
    php_nethernet_log *const log = user;

    if (log->count == log->capacity) {
        log->capacity = log->capacity != 0 ? log->capacity * 2 : 16;
        log->records = safe_erealloc(log->records, log->capacity, sizeof(php_nethernet_log_record), 0);
    }

    zval *const arguments = log->records[log->count++].arguments;

    ZVAL_STRING(&arguments[0], nethernet_log_level_name(entry->level));
    php_nethernet_log_text(&arguments[1], category->name);
    php_nethernet_log_text(&arguments[2], entry->message);
    php_nethernet_log_fields(&arguments[3], entry);
}

static void php_nethernet_log_record_free(php_nethernet_log_record *record)
{
    for (size_t index = 0; index < NETHERNET_LOG_ARGUMENTS; index++) {
        zval_ptr_dtor(&record->arguments[index]);
    }
}

php_nethernet_log *php_nethernet_log_create(zval *callable, const nethernet_log_level level)
{
    php_nethernet_log *const log = ecalloc(1, sizeof(php_nethernet_log));

    nethernet_log_logger_init(&log->logger, level, php_nethernet_log_write, log);
    ZVAL_COPY(&log->callable, callable);

    return log;
}

nethernet_log_logger *php_nethernet_log_destination(php_nethernet_log *log)
{
    return &log->logger;
}

void php_nethernet_log_deliver(php_nethernet_core *core)
{
    php_nethernet_log *const log = core->log;

    if (log == NULL || log->count == 0) {
        return;
    }

    /* What the callable does may be logged too; those records wait for the next round. */
    php_nethernet_log_record *const batch = log->records;
    const size_t count = log->count;

    log->records = NULL;
    log->count = 0;
    log->capacity = 0;

    for (size_t index = 0; index < count; index++) {
        (void)php_nethernet_call(core, &log->callable, NETHERNET_LOG_ARGUMENTS, batch[index].arguments);

        php_nethernet_log_record_free(&batch[index]);
    }

    efree(batch);
}

void php_nethernet_log_gc(zend_get_gc_buffer *buffer, const php_nethernet_log *log)
{
    if (log != NULL) {
        zend_get_gc_buffer_add_zval(buffer, (zval *)&log->callable);
    }
}

void php_nethernet_log_free(php_nethernet_log *log)
{
    if (log == NULL) {
        return;
    }

    for (size_t index = 0; index < log->count; index++) {
        php_nethernet_log_record_free(&log->records[index]);
    }

    if (log->records != NULL) {
        efree(log->records);
    }

    zval_ptr_dtor(&log->callable);
    efree(log);
}
