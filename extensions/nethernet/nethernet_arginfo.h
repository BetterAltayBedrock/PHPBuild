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

/* This is a generated file, edit nethernet.stub.php instead.
 * Stub hash: d852629bf7f41332632f0e09c5212f7579726b67 */

#include "zend_enum.h"

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_BetterAltay_Nethernet_version, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_class_BetterAltay_Nethernet_JoinRequest___construct, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime___construct, 0, 0, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, memoryBudget, IS_LONG, 0, "0")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, logger, IS_CALLABLE, 1, "null")
	ZEND_ARG_OBJ_INFO_WITH_DEFAULT_VALUE(0, logLevel, BetterAltay\\\116ethernet\\LogLevel, 0, "BetterAltay\\Nethernet\\LogLevel::Info")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_spawn, 0, 1, Fiber, 0)
	ZEND_ARG_TYPE_INFO(0, task, IS_CALLABLE, 0)
	ZEND_ARG_VARIADIC_TYPE_INFO(0, arguments, IS_MIXED, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_run, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Runtime_stop arginfo_class_BetterAltay_Nethernet_Runtime_run

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_poll, 0, 0, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, timeoutMs, IS_LONG, 0, "0")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_isActive, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_watch, 0, 1, IS_LONG, 0)
	ZEND_ARG_INFO(0, stream)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_setWatchInterest, 0, 2, IS_VOID, 0)
	ZEND_ARG_TYPE_INFO(0, watch, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, interest, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_cancelWatch, 0, 1, IS_VOID, 0)
	ZEND_ARG_TYPE_INFO(0, watch, IS_LONG, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Runtime_wake arginfo_class_BetterAltay_Nethernet_Runtime_run

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_sleep, 0, 1, IS_VOID, 0)
	ZEND_ARG_TYPE_INFO(0, milliseconds, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_listen, 0, 1, BetterAltay\\\116ethernet\\Listener, 0)
	ZEND_ARG_TYPE_INFO(0, options, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_dial, 0, 1, BetterAltay\\\116ethernet\\Session, 0)
	ZEND_ARG_TYPE_INFO(0, address, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 0, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_dialLan, 0, 2, BetterAltay\\\116ethernet\\Session, 0)
	ZEND_ARG_TYPE_INFO(0, address, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO(0, serverNetworkId, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 0, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_dialXbox, 0, 2, BetterAltay\\\116ethernet\\Session, 0)
	ZEND_ARG_OBJ_INFO(0, account, BetterAltay\\\116ethernet\\XboxAccount, 0)
	ZEND_ARG_TYPE_INFO(0, serverNetworkId, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 0, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_scanLan, 0, 0, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 0, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_query, 0, 1, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO(0, address, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 0, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_signInXbox, 0, 0, BetterAltay\\\116ethernet\\XboxAccount, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 0, "[]")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_metrics, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Runtime_generateIdentityKey arginfo_BetterAltay_Nethernet_version

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Runtime_identityThumbprint, 0, 1, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO(0, identityKey, IS_STRING, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Listener___construct arginfo_class_BetterAltay_Nethernet_JoinRequest___construct

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Listener_accept, 0, 0, BetterAltay\\\116ethernet\\Session, 1)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Listener_close arginfo_class_BetterAltay_Nethernet_Runtime_run

#define arginfo_class_BetterAltay_Nethernet_Listener_isClosed arginfo_class_BetterAltay_Nethernet_Runtime_isActive

#define arginfo_class_BetterAltay_Nethernet_Listener_endpointAddress arginfo_BetterAltay_Nethernet_version

#define arginfo_class_BetterAltay_Nethernet_Listener_lanAddress arginfo_BetterAltay_Nethernet_version

#define arginfo_class_BetterAltay_Nethernet_Listener_networkId arginfo_BetterAltay_Nethernet_version

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Listener_announce, 0, 1, IS_VOID, 0)
	ZEND_ARG_TYPE_INFO(0, announcement, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Session___construct arginfo_class_BetterAltay_Nethernet_JoinRequest___construct

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Session_receive, 0, 0, IS_STRING, 1)
	ZEND_ARG_OBJ_INFO_WITH_DEFAULT_VALUE(1, channel, BetterAltay\\\116ethernet\\MessageChannel, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Session_send, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, message, IS_STRING, 0)
	ZEND_ARG_OBJ_INFO_WITH_DEFAULT_VALUE(0, channel, BetterAltay\\\116ethernet\\MessageChannel, 0, "BetterAltay\\Nethernet\\MessageChannel::Reliable")
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Session_drain arginfo_class_BetterAltay_Nethernet_Runtime_isActive

#define arginfo_class_BetterAltay_Nethernet_Session_close arginfo_class_BetterAltay_Nethernet_Runtime_run

#define arginfo_class_BetterAltay_Nethernet_Session_isOpen arginfo_class_BetterAltay_Nethernet_Runtime_isActive

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Session_closeReason, 0, 0, BetterAltay\\\116ethernet\\CloseReason, 1)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_OBJ_INFO_EX(arginfo_class_BetterAltay_Nethernet_Session_form, 0, 0, BetterAltay\\\116ethernet\\SignalingForm, 0)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Session_remoteAddress arginfo_BetterAltay_Nethernet_version

#define arginfo_class_BetterAltay_Nethernet_Session_networkId arginfo_BetterAltay_Nethernet_version

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_Session_playerClaims, 0, 0, IS_STRING, 1)
ZEND_END_ARG_INFO()

#define arginfo_class_BetterAltay_Nethernet_Session_isPlayerVerified arginfo_class_BetterAltay_Nethernet_Runtime_isActive

#define arginfo_class_BetterAltay_Nethernet_Session_metrics arginfo_class_BetterAltay_Nethernet_Runtime_metrics

ZEND_FUNCTION(BetterAltay_Nethernet_version);
ZEND_METHOD(BetterAltay_Nethernet_JoinRequest, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, spawn);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, run);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, stop);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, poll);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, isActive);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, watch);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, setWatchInterest);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, cancelWatch);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, wake);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, sleep);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, listen);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, dial);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, dialLan);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, dialXbox);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, scanLan);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, query);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, signInXbox);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, metrics);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, generateIdentityKey);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, identityThumbprint);
ZEND_METHOD(BetterAltay_Nethernet_Listener, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Listener, accept);
ZEND_METHOD(BetterAltay_Nethernet_Listener, close);
ZEND_METHOD(BetterAltay_Nethernet_Listener, isClosed);
ZEND_METHOD(BetterAltay_Nethernet_Listener, endpointAddress);
ZEND_METHOD(BetterAltay_Nethernet_Listener, lanAddress);
ZEND_METHOD(BetterAltay_Nethernet_Listener, networkId);
ZEND_METHOD(BetterAltay_Nethernet_Listener, announce);
ZEND_METHOD(BetterAltay_Nethernet_Session, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Session, receive);
ZEND_METHOD(BetterAltay_Nethernet_Session, send);
ZEND_METHOD(BetterAltay_Nethernet_Session, drain);
ZEND_METHOD(BetterAltay_Nethernet_Session, close);
ZEND_METHOD(BetterAltay_Nethernet_Session, isOpen);
ZEND_METHOD(BetterAltay_Nethernet_Session, closeReason);
ZEND_METHOD(BetterAltay_Nethernet_Session, form);
ZEND_METHOD(BetterAltay_Nethernet_Session, remoteAddress);
ZEND_METHOD(BetterAltay_Nethernet_Session, networkId);
ZEND_METHOD(BetterAltay_Nethernet_Session, playerClaims);
ZEND_METHOD(BetterAltay_Nethernet_Session, isPlayerVerified);
ZEND_METHOD(BetterAltay_Nethernet_Session, metrics);

static const zend_function_entry ext_functions[] = {
	ZEND_RAW_FENTRY(ZEND_NS_NAME("BetterAltay\\Nethernet", "version"), zif_BetterAltay_Nethernet_version, arginfo_BetterAltay_Nethernet_version, 0, NULL, NULL)
	ZEND_FE_END
};

static const zend_function_entry class_BetterAltay_Nethernet_JoinRequest_methods[] = {
	ZEND_ME(BetterAltay_Nethernet_JoinRequest, __construct, arginfo_class_BetterAltay_Nethernet_JoinRequest___construct, ZEND_ACC_PRIVATE)
	ZEND_FE_END
};

static const zend_function_entry class_BetterAltay_Nethernet_Runtime_methods[] = {
	ZEND_ME(BetterAltay_Nethernet_Runtime, __construct, arginfo_class_BetterAltay_Nethernet_Runtime___construct, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, spawn, arginfo_class_BetterAltay_Nethernet_Runtime_spawn, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, run, arginfo_class_BetterAltay_Nethernet_Runtime_run, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, stop, arginfo_class_BetterAltay_Nethernet_Runtime_stop, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, poll, arginfo_class_BetterAltay_Nethernet_Runtime_poll, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, isActive, arginfo_class_BetterAltay_Nethernet_Runtime_isActive, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, watch, arginfo_class_BetterAltay_Nethernet_Runtime_watch, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, setWatchInterest, arginfo_class_BetterAltay_Nethernet_Runtime_setWatchInterest, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, cancelWatch, arginfo_class_BetterAltay_Nethernet_Runtime_cancelWatch, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, wake, arginfo_class_BetterAltay_Nethernet_Runtime_wake, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, sleep, arginfo_class_BetterAltay_Nethernet_Runtime_sleep, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, listen, arginfo_class_BetterAltay_Nethernet_Runtime_listen, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, dial, arginfo_class_BetterAltay_Nethernet_Runtime_dial, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, dialLan, arginfo_class_BetterAltay_Nethernet_Runtime_dialLan, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, dialXbox, arginfo_class_BetterAltay_Nethernet_Runtime_dialXbox, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, scanLan, arginfo_class_BetterAltay_Nethernet_Runtime_scanLan, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, query, arginfo_class_BetterAltay_Nethernet_Runtime_query, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, signInXbox, arginfo_class_BetterAltay_Nethernet_Runtime_signInXbox, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, metrics, arginfo_class_BetterAltay_Nethernet_Runtime_metrics, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, generateIdentityKey, arginfo_class_BetterAltay_Nethernet_Runtime_generateIdentityKey, ZEND_ACC_PUBLIC|ZEND_ACC_STATIC)
	ZEND_ME(BetterAltay_Nethernet_Runtime, identityThumbprint, arginfo_class_BetterAltay_Nethernet_Runtime_identityThumbprint, ZEND_ACC_PUBLIC|ZEND_ACC_STATIC)
	ZEND_FE_END
};

static const zend_function_entry class_BetterAltay_Nethernet_Listener_methods[] = {
	ZEND_ME(BetterAltay_Nethernet_Listener, __construct, arginfo_class_BetterAltay_Nethernet_Listener___construct, ZEND_ACC_PRIVATE)
	ZEND_ME(BetterAltay_Nethernet_Listener, accept, arginfo_class_BetterAltay_Nethernet_Listener_accept, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Listener, close, arginfo_class_BetterAltay_Nethernet_Listener_close, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Listener, isClosed, arginfo_class_BetterAltay_Nethernet_Listener_isClosed, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Listener, endpointAddress, arginfo_class_BetterAltay_Nethernet_Listener_endpointAddress, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Listener, lanAddress, arginfo_class_BetterAltay_Nethernet_Listener_lanAddress, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Listener, networkId, arginfo_class_BetterAltay_Nethernet_Listener_networkId, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Listener, announce, arginfo_class_BetterAltay_Nethernet_Listener_announce, ZEND_ACC_PUBLIC)
	ZEND_FE_END
};

static const zend_function_entry class_BetterAltay_Nethernet_Session_methods[] = {
	ZEND_ME(BetterAltay_Nethernet_Session, __construct, arginfo_class_BetterAltay_Nethernet_Session___construct, ZEND_ACC_PRIVATE)
	ZEND_ME(BetterAltay_Nethernet_Session, receive, arginfo_class_BetterAltay_Nethernet_Session_receive, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, send, arginfo_class_BetterAltay_Nethernet_Session_send, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, drain, arginfo_class_BetterAltay_Nethernet_Session_drain, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, close, arginfo_class_BetterAltay_Nethernet_Session_close, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, isOpen, arginfo_class_BetterAltay_Nethernet_Session_isOpen, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, closeReason, arginfo_class_BetterAltay_Nethernet_Session_closeReason, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, form, arginfo_class_BetterAltay_Nethernet_Session_form, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, remoteAddress, arginfo_class_BetterAltay_Nethernet_Session_remoteAddress, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, networkId, arginfo_class_BetterAltay_Nethernet_Session_networkId, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, playerClaims, arginfo_class_BetterAltay_Nethernet_Session_playerClaims, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, isPlayerVerified, arginfo_class_BetterAltay_Nethernet_Session_isPlayerVerified, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_Session, metrics, arginfo_class_BetterAltay_Nethernet_Session_metrics, ZEND_ACC_PUBLIC)
	ZEND_FE_END
};

static zend_class_entry *register_class_BetterAltay_Nethernet_NethernetException(zend_class_entry *class_entry_RuntimeException)
{
	zend_class_entry ce, *class_entry;

	INIT_NS_CLASS_ENTRY(ce, "BetterAltay\\Nethernet", "NethernetException", NULL);
	class_entry = zend_register_internal_class_with_flags(&ce, class_entry_RuntimeException, 0);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_TransportException(zend_class_entry *class_entry_BetterAltay_Nethernet_NethernetException)
{
	zend_class_entry ce, *class_entry;

	INIT_NS_CLASS_ENTRY(ce, "BetterAltay\\Nethernet", "TransportException", NULL);
	class_entry = zend_register_internal_class_with_flags(&ce, class_entry_BetterAltay_Nethernet_NethernetException, ZEND_ACC_FINAL|ZEND_ACC_NO_DYNAMIC_PROPERTIES);

	zval property_status_default_value;
	ZVAL_UNDEF(&property_status_default_value);
	zend_string *property_status_name = zend_string_init("status", sizeof("status") - 1, true);
	zend_string *property_status_class_BetterAltay_Nethernet_TransportStatus = zend_string_init("BetterAltay\\\116ethernet\\TransportStatus", sizeof("BetterAltay\\\116ethernet\\TransportStatus")-1, 1);
	zend_declare_typed_property(class_entry, property_status_name, &property_status_default_value, ZEND_ACC_PUBLIC|ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_CLASS(property_status_class_BetterAltay_Nethernet_TransportStatus, 0, 0));
	zend_string_release_ex(property_status_name, true);

	zval property_closeReason_default_value;
	ZVAL_UNDEF(&property_closeReason_default_value);
	zend_string *property_closeReason_name = zend_string_init("closeReason", sizeof("closeReason") - 1, true);
	zend_string *property_closeReason_class_BetterAltay_Nethernet_CloseReason = zend_string_init("BetterAltay\\\116ethernet\\CloseReason", sizeof("BetterAltay\\\116ethernet\\CloseReason")-1, 1);
	zend_declare_typed_property(class_entry, property_closeReason_name, &property_closeReason_default_value, ZEND_ACC_PUBLIC|ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_CLASS(property_closeReason_class_BetterAltay_Nethernet_CloseReason, 0, MAY_BE_NULL));
	zend_string_release_ex(property_closeReason_name, true);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_TransportStatus(void)
{
	zend_class_entry *class_entry = zend_register_internal_enum("BetterAltay\\Nethernet\\TransportStatus", IS_LONG, NULL);

	zval enum_case_InvalidArgument_value;
	ZVAL_LONG(&enum_case_InvalidArgument_value, 1);
	zend_enum_add_case_cstr(class_entry, "InvalidArgument", &enum_case_InvalidArgument_value);

	zval enum_case_InvalidState_value;
	ZVAL_LONG(&enum_case_InvalidState_value, 2);
	zend_enum_add_case_cstr(class_entry, "InvalidState", &enum_case_InvalidState_value);

	zval enum_case_BufferTooSmall_value;
	ZVAL_LONG(&enum_case_BufferTooSmall_value, 3);
	zend_enum_add_case_cstr(class_entry, "BufferTooSmall", &enum_case_BufferTooSmall_value);

	zval enum_case_MessageTooLarge_value;
	ZVAL_LONG(&enum_case_MessageTooLarge_value, 4);
	zend_enum_add_case_cstr(class_entry, "MessageTooLarge", &enum_case_MessageTooLarge_value);

	zval enum_case_OutOfMemory_value;
	ZVAL_LONG(&enum_case_OutOfMemory_value, 5);
	zend_enum_add_case_cstr(class_entry, "OutOfMemory", &enum_case_OutOfMemory_value);

	zval enum_case_LimitReached_value;
	ZVAL_LONG(&enum_case_LimitReached_value, 6);
	zend_enum_add_case_cstr(class_entry, "LimitReached", &enum_case_LimitReached_value);

	zval enum_case_WouldBlock_value;
	ZVAL_LONG(&enum_case_WouldBlock_value, 7);
	zend_enum_add_case_cstr(class_entry, "WouldBlock", &enum_case_WouldBlock_value);

	zval enum_case_Closed_value;
	ZVAL_LONG(&enum_case_Closed_value, 8);
	zend_enum_add_case_cstr(class_entry, "Closed", &enum_case_Closed_value);

	zval enum_case_TimedOut_value;
	ZVAL_LONG(&enum_case_TimedOut_value, 9);
	zend_enum_add_case_cstr(class_entry, "TimedOut", &enum_case_TimedOut_value);

	zval enum_case_Unreachable_value;
	ZVAL_LONG(&enum_case_Unreachable_value, 10);
	zend_enum_add_case_cstr(class_entry, "Unreachable", &enum_case_Unreachable_value);

	zval enum_case_ConnectionRefused_value;
	ZVAL_LONG(&enum_case_ConnectionRefused_value, 11);
	zend_enum_add_case_cstr(class_entry, "ConnectionRefused", &enum_case_ConnectionRefused_value);

	zval enum_case_ConnectionReset_value;
	ZVAL_LONG(&enum_case_ConnectionReset_value, 12);
	zend_enum_add_case_cstr(class_entry, "ConnectionReset", &enum_case_ConnectionReset_value);

	zval enum_case_AddressInUse_value;
	ZVAL_LONG(&enum_case_AddressInUse_value, 13);
	zend_enum_add_case_cstr(class_entry, "AddressInUse", &enum_case_AddressInUse_value);

	zval enum_case_HandshakeFailed_value;
	ZVAL_LONG(&enum_case_HandshakeFailed_value, 14);
	zend_enum_add_case_cstr(class_entry, "HandshakeFailed", &enum_case_HandshakeFailed_value);

	zval enum_case_SignalingFailed_value;
	ZVAL_LONG(&enum_case_SignalingFailed_value, 15);
	zend_enum_add_case_cstr(class_entry, "SignalingFailed", &enum_case_SignalingFailed_value);

	zval enum_case_IdentityRejected_value;
	ZVAL_LONG(&enum_case_IdentityRejected_value, 16);
	zend_enum_add_case_cstr(class_entry, "IdentityRejected", &enum_case_IdentityRejected_value);

	zval enum_case_AuthFailed_value;
	ZVAL_LONG(&enum_case_AuthFailed_value, 17);
	zend_enum_add_case_cstr(class_entry, "AuthFailed", &enum_case_AuthFailed_value);

	zval enum_case_Malformed_value;
	ZVAL_LONG(&enum_case_Malformed_value, 18);
	zend_enum_add_case_cstr(class_entry, "Malformed", &enum_case_Malformed_value);

	zval enum_case_CryptoFailure_value;
	ZVAL_LONG(&enum_case_CryptoFailure_value, 19);
	zend_enum_add_case_cstr(class_entry, "CryptoFailure", &enum_case_CryptoFailure_value);

	zval enum_case_SystemFailure_value;
	ZVAL_LONG(&enum_case_SystemFailure_value, 20);
	zend_enum_add_case_cstr(class_entry, "SystemFailure", &enum_case_SystemFailure_value);

	zval enum_case_NotFound_value;
	ZVAL_LONG(&enum_case_NotFound_value, 21);
	zend_enum_add_case_cstr(class_entry, "NotFound", &enum_case_NotFound_value);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_CloseReason(void)
{
	zend_class_entry *class_entry = zend_register_internal_enum("BetterAltay\\Nethernet\\CloseReason", IS_LONG, NULL);

	zval enum_case_Local_value;
	ZVAL_LONG(&enum_case_Local_value, 0);
	zend_enum_add_case_cstr(class_entry, "Local", &enum_case_Local_value);

	zval enum_case_Remote_value;
	ZVAL_LONG(&enum_case_Remote_value, 1);
	zend_enum_add_case_cstr(class_entry, "Remote", &enum_case_Remote_value);

	zval enum_case_TimedOut_value;
	ZVAL_LONG(&enum_case_TimedOut_value, 2);
	zend_enum_add_case_cstr(class_entry, "TimedOut", &enum_case_TimedOut_value);

	zval enum_case_Unreachable_value;
	ZVAL_LONG(&enum_case_Unreachable_value, 3);
	zend_enum_add_case_cstr(class_entry, "Unreachable", &enum_case_Unreachable_value);

	zval enum_case_HandshakeFailed_value;
	ZVAL_LONG(&enum_case_HandshakeFailed_value, 4);
	zend_enum_add_case_cstr(class_entry, "HandshakeFailed", &enum_case_HandshakeFailed_value);

	zval enum_case_SignalingFailed_value;
	ZVAL_LONG(&enum_case_SignalingFailed_value, 5);
	zend_enum_add_case_cstr(class_entry, "SignalingFailed", &enum_case_SignalingFailed_value);

	zval enum_case_IdentityRejected_value;
	ZVAL_LONG(&enum_case_IdentityRejected_value, 6);
	zend_enum_add_case_cstr(class_entry, "IdentityRejected", &enum_case_IdentityRejected_value);

	zval enum_case_ProtocolViolation_value;
	ZVAL_LONG(&enum_case_ProtocolViolation_value, 7);
	zend_enum_add_case_cstr(class_entry, "ProtocolViolation", &enum_case_ProtocolViolation_value);

	zval enum_case_Overloaded_value;
	ZVAL_LONG(&enum_case_Overloaded_value, 8);
	zend_enum_add_case_cstr(class_entry, "Overloaded", &enum_case_Overloaded_value);

	zval enum_case_RuntimeShutdown_value;
	ZVAL_LONG(&enum_case_RuntimeShutdown_value, 9);
	zend_enum_add_case_cstr(class_entry, "RuntimeShutdown", &enum_case_RuntimeShutdown_value);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_MessageChannel(void)
{
	zend_class_entry *class_entry = zend_register_internal_enum("BetterAltay\\Nethernet\\MessageChannel", IS_LONG, NULL);

	zval enum_case_Reliable_value;
	ZVAL_LONG(&enum_case_Reliable_value, 0);
	zend_enum_add_case_cstr(class_entry, "Reliable", &enum_case_Reliable_value);

	zval enum_case_Unreliable_value;
	ZVAL_LONG(&enum_case_Unreliable_value, 1);
	zend_enum_add_case_cstr(class_entry, "Unreliable", &enum_case_Unreliable_value);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_SignalingForm(void)
{
	zend_class_entry *class_entry = zend_register_internal_enum("BetterAltay\\Nethernet\\SignalingForm", IS_LONG, NULL);

	zval enum_case_Endpoint_value;
	ZVAL_LONG(&enum_case_Endpoint_value, 0);
	zend_enum_add_case_cstr(class_entry, "Endpoint", &enum_case_Endpoint_value);

	zval enum_case_Lan_value;
	ZVAL_LONG(&enum_case_Lan_value, 1);
	zend_enum_add_case_cstr(class_entry, "Lan", &enum_case_Lan_value);

	zval enum_case_Xbox_value;
	ZVAL_LONG(&enum_case_Xbox_value, 2);
	zend_enum_add_case_cstr(class_entry, "Xbox", &enum_case_Xbox_value);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_LogLevel(void)
{
	zend_class_entry *class_entry = zend_register_internal_enum("BetterAltay\\Nethernet\\LogLevel", IS_STRING, NULL);

	zval enum_case_Trace_value;
	zend_string *enum_case_Trace_value_str = zend_string_init("trace", strlen("trace"), 1);
	ZVAL_STR(&enum_case_Trace_value, enum_case_Trace_value_str);
	zend_enum_add_case_cstr(class_entry, "Trace", &enum_case_Trace_value);

	zval enum_case_Debug_value;
	zend_string *enum_case_Debug_value_str = zend_string_init("debug", strlen("debug"), 1);
	ZVAL_STR(&enum_case_Debug_value, enum_case_Debug_value_str);
	zend_enum_add_case_cstr(class_entry, "Debug", &enum_case_Debug_value);

	zval enum_case_Info_value;
	zend_string *enum_case_Info_value_str = zend_string_init("info", strlen("info"), 1);
	ZVAL_STR(&enum_case_Info_value, enum_case_Info_value_str);
	zend_enum_add_case_cstr(class_entry, "Info", &enum_case_Info_value);

	zval enum_case_Notice_value;
	zend_string *enum_case_Notice_value_str = zend_string_init("notice", strlen("notice"), 1);
	ZVAL_STR(&enum_case_Notice_value, enum_case_Notice_value_str);
	zend_enum_add_case_cstr(class_entry, "Notice", &enum_case_Notice_value);

	zval enum_case_Warning_value;
	zend_string *enum_case_Warning_value_str = zend_string_init("warning", strlen("warning"), 1);
	ZVAL_STR(&enum_case_Warning_value, enum_case_Warning_value_str);
	zend_enum_add_case_cstr(class_entry, "Warning", &enum_case_Warning_value);

	zval enum_case_Error_value;
	zend_string *enum_case_Error_value_str = zend_string_init("error", strlen("error"), 1);
	ZVAL_STR(&enum_case_Error_value, enum_case_Error_value_str);
	zend_enum_add_case_cstr(class_entry, "Error", &enum_case_Error_value);

	zval enum_case_Critical_value;
	zend_string *enum_case_Critical_value_str = zend_string_init("critical", strlen("critical"), 1);
	ZVAL_STR(&enum_case_Critical_value, enum_case_Critical_value_str);
	zend_enum_add_case_cstr(class_entry, "Critical", &enum_case_Critical_value);

	zval enum_case_Alert_value;
	zend_string *enum_case_Alert_value_str = zend_string_init("alert", strlen("alert"), 1);
	ZVAL_STR(&enum_case_Alert_value, enum_case_Alert_value_str);
	zend_enum_add_case_cstr(class_entry, "Alert", &enum_case_Alert_value);

	zval enum_case_Emergency_value;
	zend_string *enum_case_Emergency_value_str = zend_string_init("emergency", strlen("emergency"), 1);
	ZVAL_STR(&enum_case_Emergency_value, enum_case_Emergency_value_str);
	zend_enum_add_case_cstr(class_entry, "Emergency", &enum_case_Emergency_value);

	zval enum_case_Off_value;
	zend_string *enum_case_Off_value_str = zend_string_init("off", strlen("off"), 1);
	ZVAL_STR(&enum_case_Off_value, enum_case_Off_value_str);
	zend_enum_add_case_cstr(class_entry, "Off", &enum_case_Off_value);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_JoinRequest(void)
{
	zend_class_entry ce, *class_entry;

	INIT_NS_CLASS_ENTRY(ce, "BetterAltay\\Nethernet", "JoinRequest", class_BetterAltay_Nethernet_JoinRequest_methods);
	class_entry = zend_register_internal_class_with_flags(&ce, NULL, ZEND_ACC_FINAL|ZEND_ACC_NO_DYNAMIC_PROPERTIES|ZEND_ACC_NOT_SERIALIZABLE);

	zval property_form_default_value;
	ZVAL_UNDEF(&property_form_default_value);
	zend_string *property_form_name = zend_string_init("form", sizeof("form") - 1, true);
	zend_string *property_form_class_BetterAltay_Nethernet_SignalingForm = zend_string_init("BetterAltay\\\116ethernet\\SignalingForm", sizeof("BetterAltay\\\116ethernet\\SignalingForm")-1, 1);
	zend_declare_typed_property(class_entry, property_form_name, &property_form_default_value, ZEND_ACC_PUBLIC|ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_CLASS(property_form_class_BetterAltay_Nethernet_SignalingForm, 0, 0));
	zend_string_release_ex(property_form_name, true);

	zval property_networkId_default_value;
	ZVAL_UNDEF(&property_networkId_default_value);
	zend_string *property_networkId_name = zend_string_init("networkId", sizeof("networkId") - 1, true);
	zend_declare_typed_property(class_entry, property_networkId_name, &property_networkId_default_value, ZEND_ACC_PUBLIC|ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_MASK(MAY_BE_STRING));
	zend_string_release_ex(property_networkId_name, true);

	zval property_remoteAddress_default_value;
	ZVAL_UNDEF(&property_remoteAddress_default_value);
	zend_string *property_remoteAddress_name = zend_string_init("remoteAddress", sizeof("remoteAddress") - 1, true);
	zend_declare_typed_property(class_entry, property_remoteAddress_name, &property_remoteAddress_default_value, ZEND_ACC_PUBLIC|ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_MASK(MAY_BE_STRING));
	zend_string_release_ex(property_remoteAddress_name, true);

	zval property_isPlayerVerified_default_value;
	ZVAL_UNDEF(&property_isPlayerVerified_default_value);
	zend_string *property_isPlayerVerified_name = zend_string_init("isPlayerVerified", sizeof("isPlayerVerified") - 1, true);
	zend_declare_typed_property(class_entry, property_isPlayerVerified_name, &property_isPlayerVerified_default_value, ZEND_ACC_PUBLIC|ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_MASK(MAY_BE_BOOL));
	zend_string_release_ex(property_isPlayerVerified_name, true);

	zval property_playerClaims_default_value;
	ZVAL_UNDEF(&property_playerClaims_default_value);
	zend_string *property_playerClaims_name = zend_string_init("playerClaims", sizeof("playerClaims") - 1, true);
	zend_declare_typed_property(class_entry, property_playerClaims_name, &property_playerClaims_default_value, ZEND_ACC_PUBLIC|ZEND_ACC_READONLY, NULL, (zend_type) ZEND_TYPE_INIT_MASK(MAY_BE_STRING|MAY_BE_NULL));
	zend_string_release_ex(property_playerClaims_name, true);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_Runtime(void)
{
	zend_class_entry ce, *class_entry;

	INIT_NS_CLASS_ENTRY(ce, "BetterAltay\\Nethernet", "Runtime", class_BetterAltay_Nethernet_Runtime_methods);
	class_entry = zend_register_internal_class_with_flags(&ce, NULL, ZEND_ACC_FINAL|ZEND_ACC_NO_DYNAMIC_PROPERTIES|ZEND_ACC_NOT_SERIALIZABLE);

	zval const_WATCH_READABLE_value;
	ZVAL_LONG(&const_WATCH_READABLE_value, 1);
	zend_string *const_WATCH_READABLE_name = zend_string_init_interned("WATCH_READABLE", sizeof("WATCH_READABLE") - 1, true);
	zend_declare_class_constant_ex(class_entry, const_WATCH_READABLE_name, &const_WATCH_READABLE_value, ZEND_ACC_PUBLIC, NULL);
	zend_string_release_ex(const_WATCH_READABLE_name, true);

	zval const_WATCH_WRITABLE_value;
	ZVAL_LONG(&const_WATCH_WRITABLE_value, 2);
	zend_string *const_WATCH_WRITABLE_name = zend_string_init_interned("WATCH_WRITABLE", sizeof("WATCH_WRITABLE") - 1, true);
	zend_declare_class_constant_ex(class_entry, const_WATCH_WRITABLE_name, &const_WATCH_WRITABLE_value, ZEND_ACC_PUBLIC, NULL);
	zend_string_release_ex(const_WATCH_WRITABLE_name, true);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_Listener(void)
{
	zend_class_entry ce, *class_entry;

	INIT_NS_CLASS_ENTRY(ce, "BetterAltay\\Nethernet", "Listener", class_BetterAltay_Nethernet_Listener_methods);
	class_entry = zend_register_internal_class_with_flags(&ce, NULL, ZEND_ACC_FINAL|ZEND_ACC_NO_DYNAMIC_PROPERTIES|ZEND_ACC_NOT_SERIALIZABLE);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_Session(void)
{
	zend_class_entry ce, *class_entry;

	INIT_NS_CLASS_ENTRY(ce, "BetterAltay\\Nethernet", "Session", class_BetterAltay_Nethernet_Session_methods);
	class_entry = zend_register_internal_class_with_flags(&ce, NULL, ZEND_ACC_FINAL|ZEND_ACC_NO_DYNAMIC_PROPERTIES|ZEND_ACC_NOT_SERIALIZABLE);

	return class_entry;
}
