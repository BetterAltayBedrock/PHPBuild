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
 * @file nethernet.c
 * @brief Entry of the nethernet extension: its classes, its objects and the exceptions they throw.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include "php_nethernet.h"

#include "Zend/zend_enum.h"
#include "Zend/zend_exceptions.h"
#include "Zend/zend_fibers.h"
#include "ext/spl/spl_exceptions.h"
#include "ext/standard/info.h"

#include "nethernet_keys.h"

#include "nethernet_arginfo.h"

#define NETHERNET_ADDRESS_TEXT 80U

/* The enums of the stub have a case for every value of these enumerations, in the same order. */
ZEND_STATIC_ASSERT(NETHERNET_STATUS_COUNT == 22, "TransportStatus lists every status but OK");
ZEND_STATIC_ASSERT(NETHERNET_CLOSE_REASON_COUNT == 10, "CloseReason lists every close reason");
ZEND_STATIC_ASSERT(NETHERNET_LOG_LEVEL_OFF == 9, "LogLevel lists every level");

/* Methods of Fiber, looked up once: a wait calls two of them. */
zend_function *php_nethernet_fiber_start;
zend_function *php_nethernet_fiber_suspend;
zend_function *php_nethernet_fiber_resume;

static zend_class_entry *php_nethernet_ce_transport_exception;
static zend_class_entry *php_nethernet_ce_transport_status;
zend_class_entry *php_nethernet_ce_close_reason;
zend_class_entry *php_nethernet_ce_message_channel;
zend_class_entry *php_nethernet_ce_signaling_form;
zend_class_entry *php_nethernet_ce_log_level;
zend_class_entry *php_nethernet_ce_join_request;
zend_class_entry *php_nethernet_ce_runtime;
zend_class_entry *php_nethernet_ce_listener;
zend_class_entry *php_nethernet_ce_session;
static zend_object_handlers php_nethernet_runtime_handlers;
static zend_object_handlers php_nethernet_link_handlers;

php_nethernet_object *php_nethernet_object_from(zend_object *object)
{
    return (php_nethernet_object *)((char *)object - offsetof(php_nethernet_object, std));
}

zend_object *php_nethernet_enum_case(zend_class_entry *type, const int value)
{
    return zend_enum_get_case_by_id(type, PHP_NETHERNET_CASE_ID(value));
}

/* Sets a property of an object that the script gets, also a read-only one. Takes over the value. */
void php_nethernet_property_init(zval *object, const char *name, zval *value)
{
    zend_update_property(Z_OBJCE_P(object), Z_OBJ_P(object), name, strlen(name), value);
    zval_ptr_dtor(value);
}

void php_nethernet_throw_message(const nethernet_status status, const int close_reason, zend_string *message)
{
    zval exception;
    zval value;

    object_init_ex(&exception, php_nethernet_ce_transport_exception);
    ZVAL_STR(&value, message);
    php_nethernet_property_init(&exception, NETHERNET_PROPERTY_MESSAGE, &value);
    ZVAL_LONG(&value, (zend_long)status);
    php_nethernet_property_init(&exception, NETHERNET_PROPERTY_CODE, &value);

    /* TransportStatus has no case for OK, so its first case is the status 1. */
    ZVAL_OBJ_COPY(&value, php_nethernet_enum_case(php_nethernet_ce_transport_status, (int)status - 1));
    php_nethernet_property_init(&exception, NETHERNET_PROPERTY_STATUS, &value);

    if (close_reason >= 0) {
        ZVAL_OBJ_COPY(&value, php_nethernet_enum_case(php_nethernet_ce_close_reason, close_reason));
    } else {
        ZVAL_NULL(&value);
    }

    php_nethernet_property_init(&exception, NETHERNET_PROPERTY_CLOSE_REASON, &value);
    zend_throw_exception_object(&exception);
}

void php_nethernet_throw(const nethernet_status status)
{
    zend_string *const message = zend_strpprintf(0, "Network: %s", nethernet_status_name(status));

    /* The names are identifiers, such as "address_in_use". */
    for (char *at = strchr(ZSTR_VAL(message), '_'); at != NULL; at = strchr(at, '_')) {
        *at = ' ';
    }

    php_nethernet_throw_message(status, -1, message);
}

void php_nethernet_format_address(const nethernet_address *address, zval *out)
{
    char text[NETHERNET_ADDRESS_TEXT];
    const size_t size = nethernet_address_format(address, text, sizeof(text));

    ZVAL_STRINGL(out, text, size);
}

zend_object *php_nethernet_object_create(zend_class_entry *ce)
{
    php_nethernet_object *const object = zend_object_alloc(sizeof(php_nethernet_object), ce);

    zend_object_std_init(&object->std, ce);
    object_properties_init(&object->std, ce);
    object->std.handlers = ce == php_nethernet_ce_runtime ? &php_nethernet_runtime_handlers
                                                          : &php_nethernet_link_handlers;

    return &object->std;
}

/* Returns the core of a Runtime, or NULL after throwing when the runtime is gone. */
php_nethernet_core *php_nethernet_core_of(zval *self)
{
    php_nethernet_core *const core = php_nethernet_object_from(Z_OBJ_P(self))->core;

    if (core == NULL || core->runtime == NULL) {
        zend_throw_error(NULL, "The runtime is not initialized");

        return NULL;
    }

    return core;
}

php_nethernet_link *php_nethernet_link_of(zval *self)
{
    php_nethernet_link *const link = php_nethernet_object_from(Z_OBJ_P(self))->link;

    if (link == NULL) {
        zend_throw_error(NULL, "The object is not initialized");
    }

    return link;
}

PHP_FUNCTION(BetterAltay_Nethernet_version)
{
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_STRING(nethernet_version_text());
}

/* Returns a method of Fiber. */
static zend_function *php_nethernet_fiber_method(const char *name)
{
    return zend_hash_str_find_ptr(&zend_ce_fiber->function_table, name, strlen(name));
}

static PHP_MINIT_FUNCTION(nethernet)
{
    php_nethernet_fiber_start = php_nethernet_fiber_method(NETHERNET_METHOD_START);
    php_nethernet_fiber_suspend = php_nethernet_fiber_method(NETHERNET_METHOD_SUSPEND);
    php_nethernet_fiber_resume = php_nethernet_fiber_method(NETHERNET_METHOD_RESUME);

    php_nethernet_ce_transport_exception = register_class_BetterAltay_Nethernet_TransportException(
        register_class_BetterAltay_Nethernet_NethernetException(spl_ce_RuntimeException));
    php_nethernet_ce_transport_status = register_class_BetterAltay_Nethernet_TransportStatus();
    php_nethernet_ce_close_reason = register_class_BetterAltay_Nethernet_CloseReason();
    php_nethernet_ce_message_channel = register_class_BetterAltay_Nethernet_MessageChannel();
    php_nethernet_ce_signaling_form = register_class_BetterAltay_Nethernet_SignalingForm();
    php_nethernet_ce_log_level = register_class_BetterAltay_Nethernet_LogLevel();
    php_nethernet_ce_join_request = register_class_BetterAltay_Nethernet_JoinRequest();
    php_nethernet_ce_runtime = register_class_BetterAltay_Nethernet_Runtime();
    php_nethernet_ce_listener = register_class_BetterAltay_Nethernet_Listener();
    php_nethernet_ce_session = register_class_BetterAltay_Nethernet_Session();

    php_nethernet_ce_runtime->create_object = php_nethernet_object_create;
    php_nethernet_ce_listener->create_object = php_nethernet_object_create;
    php_nethernet_ce_session->create_object = php_nethernet_object_create;

    memcpy(&php_nethernet_runtime_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    php_nethernet_runtime_handlers.offset = offsetof(php_nethernet_object, std);
    php_nethernet_runtime_handlers.free_obj = php_nethernet_runtime_free;
    php_nethernet_runtime_handlers.get_gc = php_nethernet_runtime_get_gc;
    php_nethernet_runtime_handlers.clone_obj = NULL;

    memcpy(&php_nethernet_link_handlers, &std_object_handlers, sizeof(zend_object_handlers));
    php_nethernet_link_handlers.offset = offsetof(php_nethernet_object, std);
    php_nethernet_link_handlers.free_obj = php_nethernet_link_object_free;
    php_nethernet_link_handlers.get_gc = php_nethernet_link_get_gc;
    php_nethernet_link_handlers.clone_obj = NULL;

    if (php_nethernet_xbox_minit() != SUCCESS) {
        return FAILURE;
    }

    return SUCCESS;
}

static PHP_RINIT_FUNCTION(nethernet)
{
#if defined(ZTS) && defined(COMPILE_DL_NETHERNET)
    ZEND_TSRMLS_CACHE_UPDATE();
#endif

    return SUCCESS;
}

static PHP_MINFO_FUNCTION(nethernet)
{
    php_info_print_table_start();
    php_info_print_table_row(2, "nethernet support", "enabled");
    php_info_print_table_row(2, "extension version", PHP_NETHERNET_VERSION);
    php_info_print_table_row(2, "libnethernet version", nethernet_version_text());
    php_info_print_table_end();
}

/* BetterAltay\Nethernet\NethernetException extends a class of SPL, so SPL must be registered first when both are built
   into PHP. */
static const zend_module_dep php_nethernet_dependencies[] = {ZEND_MOD_REQUIRED("spl") ZEND_MOD_END};

zend_module_entry nethernet_module_entry = {
    STANDARD_MODULE_HEADER_EX,
    NULL,
    php_nethernet_dependencies,
    "nethernet",
    ext_functions,
    PHP_MINIT(nethernet),
    NULL,
    PHP_RINIT(nethernet),
    NULL,
    PHP_MINFO(nethernet),
    PHP_NETHERNET_VERSION,
    STANDARD_MODULE_PROPERTIES,
};

#ifdef COMPILE_DL_NETHERNET
#  ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#  endif
ZEND_GET_MODULE(nethernet)
#endif
