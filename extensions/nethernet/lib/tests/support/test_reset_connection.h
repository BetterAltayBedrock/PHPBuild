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
 * @file test_reset_connection.h
 * @brief Test helper that makes a TCP connection and resets it at once.
 */

#ifndef NETHERNET_TESTS_TEST_RESET_CONNECTION_H
#define NETHERNET_TESTS_TEST_RESET_CONNECTION_H

#include <stdbool.h>

#include "nethernet/address.h"

/**
 * @brief Connects to a listener and resets the connection without sending anything.
 *
 * The call blocks until the system of the listener has completed the connection; the listener itself does not have to
 * run meanwhile, so it finds a connection that is already gone when it accepts it.
 *
 * @param remote Address of the listener.
 * @return True when the connection was made.
 */
bool test_reset_connection(const nethernet_address *remote);

#endif /* NETHERNET_TESTS_TEST_RESET_CONNECTION_H */
