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
 * @file test_stun_server.h
 * @brief STUN server double that reports a fixed public address, for tests of reflexive address discovery.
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
