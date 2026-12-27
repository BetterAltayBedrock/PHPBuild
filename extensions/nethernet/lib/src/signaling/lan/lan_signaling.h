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
 * @file lan_signaling.h
 * @brief LAN signaling socket: answers discovery, learns peer addresses and carries negotiation signals.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_LAN_LAN_SIGNALING_H
#define NETHERNET_SIGNALING_LAN_LAN_SIGNALING_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/address.h"
#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "platform/runtime/worker.h"
#include "signaling/negotiation/negotiation_signal.h"

#define NETHERNET_LAN_DEFAULT_PORT      7551u  /**< Port of LAN discovery. */
#define NETHERNET_LAN_PEER_LIMIT        256u   /**< Peer addresses remembered. */
#define NETHERNET_LAN_PEER_LIFETIME_MS  60000u /**< Time a peer address is kept after its last datagram. */

/** @brief Discovery requests answered in a second: an answer is larger than its request, whose source may be forged. */
#define NETHERNET_LAN_DISCOVERY_REPLIES_PER_SECOND 64u
#define NETHERNET_LAN_SERVER_DATA_LIMIT 1024u  /**< Largest server data answered. */

/** @brief Opaque LAN signaling socket. */
typedef struct nethernet_lan_signaling nethernet_lan_signaling;

/** @brief Receivers of LAN traffic; they run on the owning worker. */
typedef struct nethernet_lan_signaling_events {
    /**
     * @brief A negotiation signal addressed to this network ID.
     *
     * @param context   Value given to nethernet_lan_signaling_open().
     * @param sender_id Network ID of the sender.
     * @param source    Address of the sender.
     * @param signal    Signal; its data is valid during the call.
     */
    void (*on_signal)(void *context, uint64_t sender_id, const nethernet_address *source,
                      const nethernet_negotiation_signal *signal);

    /**
     * @brief A discovery response; may be null.
     *
     * @param context   Value given to nethernet_lan_signaling_open().
     * @param sender_id Network ID of the server.
     * @param source    Address of the server.
     * @param data      Encoded server data, valid during the call.
     * @param size      Data size.
     */
    void (*on_response)(void *context, uint64_t sender_id, const nethernet_address *source, const uint8_t *data,
                        size_t size);
} nethernet_lan_signaling_events;

/**
 * @brief Opens a socket. Worker thread only.
 *
 * @param worker        Owning worker.
 * @param allocator     Provider; must outlive the socket.
 * @param bind_address  Local address; port zero picks a free port.
 * @param network_id    Own network ID, non-zero.
 * @param events        Receivers; copied.
 * @param context       Argument of the receivers.
 * @param out_signaling Receives the socket.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_ADDRESS_IN_USE,
 *         NETHERNET_STATUS_OUT_OF_MEMORY, NETHERNET_STATUS_CRYPTO_FAILURE or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_lan_signaling_open(nethernet_worker *worker, const nethernet_allocator *allocator,
                                              const nethernet_address *bind_address, uint64_t network_id,
                                              const nethernet_lan_signaling_events *events, void *context,
                                              nethernet_lan_signaling **out_signaling);

/** @brief Closes the socket; no receiver runs afterwards. Null is ignored. */
void nethernet_lan_signaling_close(nethernet_lan_signaling *signaling);

/**
 * @brief Sets the server data that answers discovery requests; empty data stops answering.
 *
 * @param signaling Socket.
 * @param data      Encoded server data; copied.
 * @param size      Data size, at most NETHERNET_LAN_SERVER_DATA_LIMIT.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_INVALID_ARGUMENT.
 */
nethernet_status nethernet_lan_signaling_set_server_data(nethernet_lan_signaling *signaling, const uint8_t *data,
                                                         size_t size);

/**
 * @brief Sends a negotiation signal.
 *
 * @param signaling    Socket.
 * @param recipient_id Network ID of the receiver.
 * @param destination  Address of the receiver, or null for the address last seen from @p recipient_id.
 * @param signal       Signal.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_UNREACHABLE when no address is known, or the statuses of
 *         nethernet_udp_socket_send().
 */
nethernet_status nethernet_lan_signaling_send(nethernet_lan_signaling *signaling, uint64_t recipient_id,
                                              const nethernet_address *destination,
                                              const nethernet_negotiation_signal *signal);

/**
 * @brief Sends a discovery request.
 *
 * @param signaling   Socket.
 * @param destination Broadcast address, or the address of one server.
 * @return The statuses of nethernet_udp_socket_send().
 */
nethernet_status nethernet_lan_signaling_request(nethernet_lan_signaling *signaling,
                                                 const nethernet_address *destination);

/** @brief Returns the bound address. */
nethernet_address nethernet_lan_signaling_local_address(const nethernet_lan_signaling *signaling);

#endif /* NETHERNET_SIGNALING_LAN_LAN_SIGNALING_H */
