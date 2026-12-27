/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file interface_addresses_os.h
 * @brief Platform enumeration of interface addresses.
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
