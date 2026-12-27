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
 * @file interface_addresses_os.h
 * @brief Platform enumeration of interface addresses.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_INTERFACE_ADDRESSES_INTERFACE_ADDRESSES_OS_H
#define NETHERNET_PLATFORM_NET_INTERFACE_ADDRESSES_INTERFACE_ADDRESSES_OS_H

#include <stdbool.h>

#include "nethernet/address.h"
#include "nethernet/status.h"

/**
 * @brief Receives one address of an interface that is up and not loopback.
 *
 * @param context Value given to nethernet_interface_addresses_os_visit().
 * @param address Address with port zero.
 * @return False to stop the enumeration.
 */
typedef bool (*nethernet_interface_address_visitor)(void *context, const nethernet_address *address);

/**
 * @brief Visits the unicast addresses of the interfaces.
 *
 * @param visitor Called once per address.
 * @param context Argument of @p visitor.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_interface_addresses_os_visit(nethernet_interface_address_visitor visitor, void *context);

#endif /* NETHERNET_PLATFORM_NET_INTERFACE_ADDRESSES_INTERFACE_ADDRESSES_OS_H */
