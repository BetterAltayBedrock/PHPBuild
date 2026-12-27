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
 * @file dtls_transport.h
 * @brief DTLS 1.2 association over an ICE path, without I/O or clocks of its own.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_DTLS_DTLS_TRANSPORT_H
#define NETHERNET_SECURITY_DTLS_DTLS_TRANSPORT_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "security/crypto/digest.h"
#include "security/dtls/dtls_profile.h"
#include "security/tls/tls_profile.h"

/**
 * @brief One DTLS association.
 *
 * The owner passes received records to nethernet_dtls_transport_receive(), calls
 * nethernet_dtls_transport_poll() at the time it returns and transmits what the send callback hands
 * over. Not synchronized.
 */
typedef struct nethernet_dtls_transport nethernet_dtls_transport;

/** @brief Largest plaintext record accepted by nethernet_dtls_transport_send(). */
#define NETHERNET_DTLS_PLAINTEXT_LIMIT 1100u

/** @brief Largest application record of a transport made with nethernet_dtls_transport_create_for_server(). */
#define NETHERNET_DTLS_RELAY_PLAINTEXT_LIMIT 1300u

/** @brief Side of the handshake, from the a=setup attribute of the SDP. */
typedef enum nethernet_dtls_role {
    NETHERNET_DTLS_ROLE_CLIENT = 0, /**< "active": sends the first handshake message. */
    NETHERNET_DTLS_ROLE_SERVER,     /**< "passive": waits for the peer. */
} nethernet_dtls_role;

/** @brief Association state. */
typedef enum nethernet_dtls_state {
    NETHERNET_DTLS_STATE_HANDSHAKING = 0, /**< Handshake in progress. */
    NETHERNET_DTLS_STATE_CONNECTED,       /**< Application data flows. */
    NETHERNET_DTLS_STATE_CLOSED,          /**< Closed by either side with close_notify. */
    NETHERNET_DTLS_STATE_FAILED,          /**< Handshake or record processing failed. */
} nethernet_dtls_state;

/** @brief Callbacks of a transport. They must not destroy the transport. */
typedef struct nethernet_dtls_transport_callbacks {
    /** @brief Transmits one datagram of DTLS records. */
    void (*send)(void *context, const uint8_t *data, size_t size);

    /** @brief Delivers one decrypted application record. */
    void (*on_data)(void *context, const uint8_t *data, size_t size);

    /**
     * @brief Reports a state change.
     *
     * @param context Value given with the callbacks.
     * @param state   New state.
     * @param reason  NETHERNET_STATUS_OK when connected or closed by the peer; NETHERNET_STATUS_IDENTITY_REJECTED
     *                when the peer certificate does not match the fingerprint; otherwise the failure.
     */
    void (*on_state)(void *context, nethernet_dtls_state state, nethernet_status reason);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_dtls_transport_callbacks;

/**
 * @brief Creates a transport.
 *
 * @param allocator          Provider of the transport; must outlive it.
 * @param profile            Local credentials and settings; must outlive the transport.
 * @param role               Handshake side.
 * @param remote_fingerprint SHA-256 fingerprint the peer certificate must have.
 * @param callbacks          Callbacks; copied.
 * @param out_transport      Receives the transport, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_dtls_transport_create(const nethernet_allocator *allocator,
                                                 const nethernet_dtls_profile *profile, nethernet_dtls_role role,
                                                 const uint8_t remote_fingerprint[NETHERNET_SHA256_SIZE],
                                                 const nethernet_dtls_transport_callbacks *callbacks,
                                                 nethernet_dtls_transport **out_transport);

/**
 * @brief Creates a transport whose peer is identified by its certificate chain instead of by a fingerprint.
 *
 * It is the transport of "turns:" servers reached over UDP: a client verifies the chain against the trust anchors
 * of the profile and the certificate against @p server_name; a server presents the certificate of the profile.
 *
 * @param allocator     Provider of the transport; must outlive it.
 * @param profile       Datagram profile; must outlive the transport.
 * @param role          Side of the handshake.
 * @param server_name   Host the certificate must name; required for a client, ignored for a server.
 * @param callbacks     Callbacks; copied.
 * @param out_transport Receives the transport, or null on failure.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 * NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_dtls_transport_create_for_server(const nethernet_allocator *allocator,
                                                            const nethernet_tls_profile *profile,
                                                            nethernet_dtls_role role, const char *server_name,
                                                            const nethernet_dtls_transport_callbacks *callbacks,
                                                            nethernet_dtls_transport **out_transport);

/**
 * @brief Frees the transport without notifying the peer.
 *
 * @param transport Transport; null is ignored.
 */
void nethernet_dtls_transport_destroy(nethernet_dtls_transport *transport);

/**
 * @brief Starts the handshake; the client side sends its first flight.
 *
 * @param transport Transport.
 * @param now_ms    Current time.
 */
void nethernet_dtls_transport_start(nethernet_dtls_transport *transport, uint64_t now_ms);

/**
 * @brief Processes one received datagram of DTLS records.
 *
 * @param transport Transport.
 * @param data      Datagram.
 * @param size      Datagram size.
 * @param now_ms    Current time.
 */
void nethernet_dtls_transport_receive(nethernet_dtls_transport *transport, const uint8_t *data, size_t size,
                                      uint64_t now_ms);

/**
 * @brief Retransmits handshake flights that are due.
 *
 * @param transport Transport.
 * @param now_ms    Current time.
 * @return Time of the next call, or UINT64_MAX when nothing is scheduled.
 */
uint64_t nethernet_dtls_transport_poll(nethernet_dtls_transport *transport, uint64_t now_ms);

/**
 * @brief Encrypts and sends one application record.
 *
 * @param transport Connected transport.
 * @param data      Plaintext.
 * @param size      Plaintext size; at most NETHERNET_DTLS_PLAINTEXT_LIMIT.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE, NETHERNET_STATUS_MESSAGE_TOO_LARGE or
 *         NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_dtls_transport_send(nethernet_dtls_transport *transport, const void *data, size_t size);

/**
 * @brief Sends close_notify and stops the association; no callback follows.
 *
 * @param transport Transport.
 */
void nethernet_dtls_transport_close(nethernet_dtls_transport *transport);

/** @brief Returns the current state. */
nethernet_dtls_state nethernet_dtls_transport_state(const nethernet_dtls_transport *transport);

#endif /* NETHERNET_SECURITY_DTLS_DTLS_TRANSPORT_H */
