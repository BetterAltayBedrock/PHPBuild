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
 * @file stun_binding.h
 * @brief Binding transactions with a STUN server that reveal the public address of a socket (RFC 8489 section 3).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_STUN_BINDING_H
#define NETHERNET_TRANSPORT_ICE_STUN_BINDING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/status.h"
#include "transport/ice/stun_constants.h"

/** @brief Size of a Binding request written by nethernet_stun_binding_request_write(). */
#define NETHERNET_STUN_BINDING_REQUEST_SIZE 28u

/**
 * @brief Writes an unauthenticated Binding request that ends with FINGERPRINT.
 *
 * @param transaction_id Transaction identifier, random.
 * @param out            Destination of NETHERNET_STUN_BINDING_REQUEST_SIZE bytes.
 * @return NETHERNET_STATUS_OK.
 */
nethernet_status nethernet_stun_binding_request_write(const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE],
                                                      uint8_t out[NETHERNET_STUN_BINDING_REQUEST_SIZE]);

/**
 * @brief Tells whether a datagram is a Binding response, success or error.
 *
 * @param data Datagram.
 * @param size Its size.
 * @return True for a Binding response header; the message is not validated.
 */
bool nethernet_stun_binding_is_response(const uint8_t *data, size_t size);

/**
 * @brief Reads the reflexive address of a Binding success response.
 *
 * @param data               Datagram.
 * @param size               Its size.
 * @param transaction_id     Identifier of the request.
 * @param out_mapped_address Receives XOR-MAPPED-ADDRESS.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT when the transaction differs,
 *         NETHERNET_STATUS_CONNECTION_REFUSED for an error response, or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_stun_binding_response_read(const uint8_t *data, size_t size,
                                                      const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE],
                                                      nethernet_address *out_mapped_address);

#endif /* NETHERNET_TRANSPORT_ICE_STUN_BINDING_H */
