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
 * @file test_reset_connection.h
 * @brief Test helper that makes a TCP connection and resets it at once.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
