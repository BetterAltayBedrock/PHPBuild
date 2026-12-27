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
 * @file relay.h
 * @brief TURN relay servers for hosts and dialers that cannot be reached directly.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_RELAY_H
#define NETHERNET_RELAY_H

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Most TURN servers accepted by a listener or a dial. */
#define NETHERNET_TURN_SERVER_LIMIT 4u

/**
 * @brief TURN server reached over UDP, TCP or TLS with long-term credentials; the relayed transport is always UDP.
 * Each session port keeps one allocation on the
 * first server that grants it and moves to the next one when it is lost.
 */
typedef struct nethernet_turn_server {
    const char *url;      /**< "turn:host[:port][?transport=udp|tcp]" or "turns:host[:port]" for TLS over TCP. */
    const char *username; /**< User name, at most 255 bytes. */
    const char *password; /**< Password, at most 255 bytes. */
    const char *trust_anchors_pem; /**< Authorities trusted for a "turns:" server; null uses the system store. */
} nethernet_turn_server;

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_RELAY_H */
