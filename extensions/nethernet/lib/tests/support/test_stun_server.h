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
 * @file test_stun_server.h
 * @brief STUN server double that reports a fixed public address, for tests of reflexive address discovery.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TESTS_TEST_STUN_SERVER_H
#define NETHERNET_TESTS_TEST_STUN_SERVER_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"

/** @brief Public address reported by the doubles: 203.0.113.7:40000. */
extern const nethernet_address test_stun_public_address;

/** @brief Server running on its own thread. */
typedef struct test_stun_server test_stun_server;

/**
 * @brief Writes the success response to a Binding request.
 * @param request  Received datagram.
 * @param size     Its size.
 * @param mapped   Address to report.
 * @param out      Destination.
 * @param capacity Destination size, at least 64 bytes.
 * @return Response size, or zero when the datagram is not a Binding request.
 */
size_t test_stun_answer(const uint8_t *request, size_t size, const nethernet_address *mapped, uint8_t *out,
                        size_t capacity);

/**
 * @brief Starts a server on 127.0.0.1 with a free port that reports test_stun_public_address.
 * @return Server, or null when the socket or the thread cannot be started.
 */
test_stun_server *test_stun_server_start(void);

/** @brief Returns the port of the server. */
uint16_t test_stun_server_port(const test_stun_server *server);

/** @brief Returns the number of Binding requests answered. Any thread. */
uint32_t test_stun_server_requests(const test_stun_server *server);

/** @brief Stops the thread and frees the server. */
void test_stun_server_stop(test_stun_server *server);

#endif /* NETHERNET_TESTS_TEST_STUN_SERVER_H */
