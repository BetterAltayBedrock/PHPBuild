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
 * @file test_websocket_server.h
 * @brief Minimal WebSocket server for tests: accepts connections, answers the handshake and exchanges text frames.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TESTS_TEST_WEBSOCKET_SERVER_H
#define NETHERNET_TESTS_TEST_WEBSOCKET_SERVER_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "platform/net/event_loop/event_loop.h"

/** @brief Server. */
typedef struct test_websocket_server test_websocket_server;

/** @brief One accepted connection. */
typedef struct test_websocket_peer test_websocket_peer;

/**
 * @brief Receives a text message from a peer.
 *
 * @param context Value given to test_websocket_server_open().
 * @param peer    Sender.
 * @param data    Text, followed by a NUL so handlers may use string functions on it.
 * @param size    Text size.
 */
typedef void (*test_websocket_handler)(void *context, test_websocket_peer *peer, const char *data, size_t size);

/**
 * @brief Opens a server on 127.0.0.1 with a free port.
 *
 * @param loop      Loop that drives the server.
 * @param allocator Provider.
 * @param handler   Message receiver.
 * @param context   Argument of @p handler.
 * @return Server.
 */
test_websocket_server *test_websocket_server_open(nethernet_event_loop *loop, const nethernet_allocator *allocator,
                                                  test_websocket_handler handler, void *context);

/** @brief Returns the port. */
uint16_t test_websocket_server_port(const test_websocket_server *server);

/** @brief Returns the head of the last handshake request, terminated. */
const char *test_websocket_server_last_request(const test_websocket_server *server);

/** @brief Returns the number of handshakes answered. */
int test_websocket_server_handshakes(const test_websocket_server *server);

/** @brief Returns the most recent open peer, or null. */
test_websocket_peer *test_websocket_server_peer(test_websocket_server *server);

/** @brief Returns the handshake request head of a peer, terminated. */
const char *test_websocket_peer_request(const test_websocket_peer *peer);

/** @brief Calls @p visit for every open peer. */
void test_websocket_server_each(test_websocket_server *server, void (*visit)(test_websocket_peer *peer, void *context),
                                void *context);

/** @brief Sends a text message to a peer. */
void test_websocket_server_send(test_websocket_peer *peer, const char *text);

/** @brief Sends a close frame with a code and drops the connection. */
void test_websocket_server_drop(test_websocket_peer *peer, uint16_t code);

/** @brief Closes the server and every peer. */
void test_websocket_server_close(test_websocket_server *server);

#endif /* NETHERNET_TESTS_TEST_WEBSOCKET_SERVER_H */
