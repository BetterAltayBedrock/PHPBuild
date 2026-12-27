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

/* This is a generated file, edit nethernet_xbox.stub.php instead.
 * Stub hash: cce1dc42af91a2bac48531d59fa3405e308e47ac */

#include "zend_enum.h"

ZEND_BEGIN_ARG_INFO_EX(arginfo_class_BetterAltay_Nethernet_XboxAccount___construct, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_XboxAccount_profile, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_XboxAccount_close, 0, 0, IS_VOID, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_class_BetterAltay_Nethernet_XboxAccount_isClosed, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_METHOD(BetterAltay_Nethernet_XboxAccount, __construct);
ZEND_METHOD(BetterAltay_Nethernet_XboxAccount, profile);
ZEND_METHOD(BetterAltay_Nethernet_XboxAccount, close);
ZEND_METHOD(BetterAltay_Nethernet_XboxAccount, isClosed);

static const zend_function_entry class_BetterAltay_Nethernet_XboxAccount_methods[] = {
	ZEND_ME(BetterAltay_Nethernet_XboxAccount, __construct, arginfo_class_BetterAltay_Nethernet_XboxAccount___construct, ZEND_ACC_PRIVATE)
	ZEND_ME(BetterAltay_Nethernet_XboxAccount, profile, arginfo_class_BetterAltay_Nethernet_XboxAccount_profile, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_XboxAccount, close, arginfo_class_BetterAltay_Nethernet_XboxAccount_close, ZEND_ACC_PUBLIC)
	ZEND_ME(BetterAltay_Nethernet_XboxAccount, isClosed, arginfo_class_BetterAltay_Nethernet_XboxAccount_isClosed, ZEND_ACC_PUBLIC)
	ZEND_FE_END
};

static zend_class_entry *register_class_BetterAltay_Nethernet_XboxJoinability(void)
{
	zend_class_entry *class_entry = zend_register_internal_enum("BetterAltay\\Nethernet\\XboxJoinability", IS_LONG, NULL);

	zval enum_case_FriendsOfFriends_value;
	ZVAL_LONG(&enum_case_FriendsOfFriends_value, 0);
	zend_enum_add_case_cstr(class_entry, "FriendsOfFriends", &enum_case_FriendsOfFriends_value);

	zval enum_case_Friends_value;
	ZVAL_LONG(&enum_case_Friends_value, 1);
	zend_enum_add_case_cstr(class_entry, "Friends", &enum_case_Friends_value);

	zval enum_case_InviteOnly_value;
	ZVAL_LONG(&enum_case_InviteOnly_value, 2);
	zend_enum_add_case_cstr(class_entry, "InviteOnly", &enum_case_InviteOnly_value);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_XboxSignaling(void)
{
	zend_class_entry *class_entry = zend_register_internal_enum("BetterAltay\\Nethernet\\XboxSignaling", IS_LONG, NULL);

	zval enum_case_JsonRpc_value;
	ZVAL_LONG(&enum_case_JsonRpc_value, 0);
	zend_enum_add_case_cstr(class_entry, "JsonRpc", &enum_case_JsonRpc_value);

	zval enum_case_WebSocket_value;
	ZVAL_LONG(&enum_case_WebSocket_value, 1);
	zend_enum_add_case_cstr(class_entry, "WebSocket", &enum_case_WebSocket_value);

	return class_entry;
}

static zend_class_entry *register_class_BetterAltay_Nethernet_XboxAccount(void)
{
	zend_class_entry ce, *class_entry;

	INIT_NS_CLASS_ENTRY(ce, "BetterAltay\\Nethernet", "XboxAccount", class_BetterAltay_Nethernet_XboxAccount_methods);
	class_entry = zend_register_internal_class_with_flags(&ce, NULL, ZEND_ACC_FINAL|ZEND_ACC_NO_DYNAMIC_PROPERTIES|ZEND_ACC_NOT_SERIALIZABLE);

	return class_entry;
}
