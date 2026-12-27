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
 * @file test_turn_server.h
 * @brief TURN server double over UDP, TCP and TLS on loopback: long-term authentication, allocations with real relayed
 * sockets, permissions, channel bindings, Send and Data indications. Runs on its own thread.
 */

#ifndef NETHERNET_TESTS_TEST_TURN_SERVER_H
#define NETHERNET_TESTS_TEST_TURN_SERVER_H

#include <stdint.h>

/** @brief Server. */
typedef struct test_turn_server test_turn_server;

/** @brief User name accepted by the double. */
#define TEST_TURN_USERNAME "relay-user"

/** @brief Password accepted by the double. */
#define TEST_TURN_PASSWORD "relay-pass"

/**
 * @brief Starts a server on 127.0.0.1 with a free port.
 * @return Server, or null when it cannot be started.
 */
test_turn_server *test_turn_server_start(void);

/** @brief Returns the port of the server. */
uint16_t test_turn_server_port(const test_turn_server *server);

/** @brief Returns the port that accepts TCP connections. */
uint16_t test_turn_server_tcp_port(const test_turn_server *server);

/** @brief Returns the port that accepts TLS connections with the certificate of test_certificates.h. */
uint16_t test_turn_server_tls_port(const test_turn_server *server);

/** @brief Returns the number of TCP and TLS connections accepted so far. Any thread. */
uint32_t test_turn_server_stream_clients(test_turn_server *server);

/** @brief Returns how many clients completed a DTLS handshake on the datagram port. */
uint32_t test_turn_server_dtls_clients(test_turn_server *server);

/** @brief Returns the number of allocations granted so far. Any thread. */
uint32_t test_turn_server_allocations(test_turn_server *server);

/** @brief Returns the number of datagrams relayed to peers so far. Any thread. */
uint32_t test_turn_server_relayed_out(test_turn_server *server);

/** @brief Returns the number of datagrams relayed from peers so far. Any thread. */
uint32_t test_turn_server_relayed_in(const test_turn_server *server);

/** @brief Returns the number of allocations released by their clients. Any thread. */
uint32_t test_turn_server_releases(test_turn_server *server);

/** @brief Stops the thread, closes every socket and frees the server. */
void test_turn_server_stop(test_turn_server *server);

#endif /* NETHERNET_TESTS_TEST_TURN_SERVER_H */
