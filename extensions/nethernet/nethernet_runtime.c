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
 * @file nethernet_runtime.c
 * @brief Methods of BetterAltay\Nethernet\Runtime, except for those that open something.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "Zend/zend_enum.h"
#include "Zend/zend_exceptions.h"
#include "Zend/zend_fibers.h"
#include "ext/standard/md5.h"
#include "nethernet_keys.h"

/* Longest wait of one round of run(), so that stop() from a signal handler is noticed. */
#define NETHERNET_RUN_ROUND_MS 250U

PHP_METHOD(BetterAltay_Nethernet_Runtime, __construct)
{
    php_nethernet_object *const object = php_nethernet_object_from(Z_OBJ_P(ZEND_THIS));
    nethernet_runtime_config config;
    nethernet_runtime *runtime = NULL;
    zend_long budget = 0;
    zend_fcall_info logger = empty_fcall_info;
    zend_fcall_info_cache logger_cache = empty_fcall_info_cache;
    int level = PHP_NETHERNET_CASE_ID(NETHERNET_LOG_LEVEL_INFO);
    php_nethernet_log *log = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 3)
    Z_PARAM_OPTIONAL
    Z_PARAM_LONG(budget)
    Z_PARAM_FUNC_OR_NULL(logger, logger_cache)
    Z_PARAM_ENUM(level, php_nethernet_ce_log_level)
    ZEND_PARSE_PARAMETERS_END();

    if (object->core != NULL) {
        zend_throw_error(NULL, "The runtime is already initialized");
        RETURN_THROWS();
    }

    if (budget < 0) {
        zend_argument_value_error(1, "must be greater than or equal to 0");
        RETURN_THROWS();
    }

    nethernet_runtime_config_init(&config);
    config.worker_count = 0;
    config.memory_budget_bytes = (uint64_t)budget;

    if (ZEND_FCI_INITIALIZED(logger)) {
        log = php_nethernet_log_create(&logger.function_name,
                                       (nethernet_log_level)PHP_NETHERNET_CASE_VALUE(level));
        config.logger = php_nethernet_log_destination(log);
    }

    const nethernet_status status = nethernet_runtime_create(&config, &runtime);

    if (status != NETHERNET_STATUS_OK) {
        php_nethernet_log_free(log);
        php_nethernet_throw(status);
        RETURN_THROWS();
    }

    object->core = ecalloc(1, sizeof(php_nethernet_core));
    object->core->runtime = runtime;
    object->core->references = 1;
    object->core->log = log;
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, spawn)
{
    zend_fcall_info fci;
    zend_fcall_info_cache fcc;
    zval *arguments = NULL;
    uint32_t argument_count = 0;
    zval fiber;

    ZEND_PARSE_PARAMETERS_START(1, -1)
    Z_PARAM_FUNC(fci, fcc)
    Z_PARAM_VARIADIC('*', arguments, argument_count)
    ZEND_PARSE_PARAMETERS_END();

    if (php_nethernet_core_of(ZEND_THIS) == NULL) {
        RETURN_THROWS();
    }

    object_init_ex(&fiber, zend_ce_fiber);
    zend_call_known_instance_method_with_1_params(zend_ce_fiber->constructor, Z_OBJ(fiber), NULL, &fci.function_name);

    if (EG(exception) == NULL) {
        zend_call_known_instance_method(php_nethernet_fiber_start, Z_OBJ(fiber), NULL, argument_count, arguments);
    }

    if (EG(exception) != NULL) {
        zval_ptr_dtor(&fiber);
        RETURN_THROWS();
    }

    RETURN_COPY_VALUE(&fiber);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, run)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    core->stopping = false;

    while (!core->stopping && (core->waiting != 0 || core->ready_count != 0)) {
        if (!php_nethernet_core_round(core, NETHERNET_RUN_ROUND_MS)) {
            RETURN_THROWS();
        }
    }
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, stop)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    core->stopping = true;
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, poll)
{
    zend_long timeout = 0;

    ZEND_PARSE_PARAMETERS_START(0, 1)
    Z_PARAM_OPTIONAL
    Z_PARAM_LONG(timeout)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    if (timeout < 0 || timeout > UINT32_MAX) {
        zend_argument_value_error(1, "must be between 0 and %u", UINT32_MAX);
        RETURN_THROWS();
    }

    if (!php_nethernet_core_round(core, (uint32_t)timeout)) {
        RETURN_THROWS();
    }

    php_nethernet_watches_take(core, return_value);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, isActive)
{
    ZEND_PARSE_PARAMETERS_NONE();

    const php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    RETURN_BOOL(core->waiting != 0 || core->ready_count != 0);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, sleep)
{
    zend_long milliseconds = 0;

    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_LONG(milliseconds)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    if (milliseconds < 0) {
        zend_argument_value_error(1, "must be greater than or equal to 0");
        RETURN_THROWS();
    }

    if (!php_nethernet_may_wait()) {
        RETURN_THROWS();
    }

    if (core->timer_count == core->timer_capacity) {
        core->timer_capacity = core->timer_capacity != 0 ? core->timer_capacity * 2 : 16;
        core->timers = safe_erealloc(core->timers, core->timer_capacity, sizeof(php_nethernet_timer), 0);
    }

    /* The timer takes the reference that the waiter would hold. */
    php_nethernet_timer *const timer = &core->timers[core->timer_count++];

    timer->due_ms = php_nethernet_now_ms() + (uint64_t)milliseconds;
    timer->fiber = &EG(active_fiber)->std;
    GC_ADDREF(timer->fiber);

    if (!php_nethernet_core_suspend(core)) {
        RETURN_THROWS();
    }
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, signInXbox)
{
    HashTable *options = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 1)
    Z_PARAM_OPTIONAL
    Z_PARAM_ARRAY_HT(options)
    ZEND_PARSE_PARAMETERS_END();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL || !php_nethernet_may_wait()) {
        RETURN_THROWS();
    }

    php_nethernet_xbox_account_create(core, options, return_value);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, metrics)
{
    nethernet_runtime_metrics metrics;

    ZEND_PARSE_PARAMETERS_NONE();

    php_nethernet_core *const core = php_nethernet_core_of(ZEND_THIS);

    if (core == NULL) {
        RETURN_THROWS();
    }

    nethernet_runtime_read_metrics(core->runtime, &metrics);
    array_init(return_value);
    add_assoc_long(return_value, NETHERNET_KEY_MEMORY_IN_USE, (zend_long)metrics.memory_in_use_bytes);
    add_assoc_long(return_value, NETHERNET_KEY_MEMORY_PEAK, (zend_long)metrics.memory_peak_bytes);
    add_assoc_long(return_value, NETHERNET_KEY_MEMORY_REFUSALS, (zend_long)metrics.memory_refusals);
    add_assoc_long(return_value, NETHERNET_KEY_TASKS_EXECUTED, (zend_long)metrics.tasks_executed);
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, generateIdentityKey)
{
    uint8_t key[NETHERNET_IDENTITY_KEY_SIZE];

    ZEND_PARSE_PARAMETERS_NONE();

    const nethernet_status status = nethernet_identity_key_generate(key);

    if (status != NETHERNET_STATUS_OK) {
        php_nethernet_throw(status);
        RETURN_THROWS();
    }

    RETVAL_STRINGL((const char *)key, sizeof(key));
    ZEND_SECURE_ZERO(key, sizeof(key));
}

PHP_METHOD(BetterAltay_Nethernet_Runtime, identityThumbprint)
{
    zend_string *key = NULL;
    uint8_t thumbprint[NETHERNET_IDENTITY_THUMBPRINT_SIZE];
    char hex[(NETHERNET_IDENTITY_THUMBPRINT_SIZE * 2) + 1];

    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STR(key)
    ZEND_PARSE_PARAMETERS_END();

    if (ZSTR_LEN(key) != NETHERNET_IDENTITY_KEY_SIZE) {
        zend_argument_value_error(1, "must be a key of generateIdentityKey()");
        RETURN_THROWS();
    }

    const nethernet_status status = nethernet_identity_key_thumbprint((const uint8_t *)ZSTR_VAL(key), thumbprint);

    if (status != NETHERNET_STATUS_OK) {
        php_nethernet_throw(status);
        RETURN_THROWS();
    }

    make_digest_ex(hex, thumbprint, NETHERNET_IDENTITY_THUMBPRINT_SIZE);
    RETURN_STRINGL(hex, NETHERNET_IDENTITY_THUMBPRINT_SIZE * 2);
}
