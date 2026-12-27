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
 * @file websocket_handshake.h
 * @brief WebSocket opening handshake: the client request and the check of the server response.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_WEBSOCKET_WEBSOCKET_HANDSHAKE_H
#define NETHERNET_WEB_WEBSOCKET_WEBSOCKET_HANDSHAKE_H

#include <stddef.h>

#include "nethernet/status.h"
#include "core/encoding/text_builder.h"

#define NETHERNET_WEBSOCKET_KEY_SIZE   24u   /**< Base64 text of the 16-byte request key. */
#define NETHERNET_WEBSOCKET_HEAD_LIMIT 8192u /**< Largest response head accepted. */

/**
 * @brief Writes the upgrade request.
 *
 * @param builder     Destination.
 * @param host        Value of the Host header.
 * @param target      Request target.
 * @param key         Request key, NETHERNET_WEBSOCKET_KEY_SIZE characters.
 * @param subprotocol Subprotocol requested, or null.
 * @param headers     Further header lines, each ending with CRLF, or null.
 */
void nethernet_websocket_handshake_write(nethernet_text_builder *builder, const char *host, const char *target,
                                         const char *key, const char *subprotocol, const char *headers);

/**
 * @brief Generates a request key.
 *
 * @param out Receives NETHERNET_WEBSOCKET_KEY_SIZE characters and a terminator.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_websocket_handshake_key(char out[NETHERNET_WEBSOCKET_KEY_SIZE + 1]);

/**
 * @brief Checks a response head: status 101, upgrade to websocket and the accept value derived from the key.
 *
 * @param head Head text up to and including the blank line.
 * @param size Head size.
 * @param key  Request key.
 * @param out_status Receives the status code, or zero when the status line is unreadable.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED, or NETHERNET_STATUS_SIGNALING_FAILED for another status or a
 * wrong
 *         accept value.
 */
nethernet_status nethernet_websocket_handshake_check(const char *head, size_t size, const char *key, int *out_status);

#endif /* NETHERNET_WEB_WEBSOCKET_WEBSOCKET_HANDSHAKE_H */
