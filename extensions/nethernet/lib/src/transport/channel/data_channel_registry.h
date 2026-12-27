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
 * @file data_channel_registry.h
 * @brief Data channels of one SCTP association: in-band negotiation, message routing and closing.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_CHANNEL_DATA_CHANNEL_REGISTRY_H
#define NETHERNET_TRANSPORT_CHANNEL_DATA_CHANNEL_REGISTRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"
#include "transport/channel/data_channel.h"
#include "transport/sctp/sctp_association.h"

/** @brief Callbacks; they must not release the registry. */
typedef struct nethernet_data_channel_callbacks {
    /** @brief The peer opened a channel, or acknowledged one opened locally. */
    void (*on_open)(void *context, nethernet_data_channel *channel);

    /** @brief A message arrived; the bytes are valid during the call only. */
    void (*on_message)(void *context, nethernet_data_channel *channel, bool binary, const uint8_t *data, size_t size);

    /** @brief The channel closed; it is freed when the call returns. */
    void (*on_closed)(void *context, nethernet_data_channel *channel);

    /** @brief Argument of the callbacks. */
    void *context;
} nethernet_data_channel_callbacks;

/** @brief Parameters of a channel opened locally. */
typedef struct nethernet_data_channel_options {
    const char *label;    /**< Label, UTF-8. */
    const char *protocol; /**< Subprotocol, UTF-8; may be empty. */
    uint8_t channel_type; /**< A nethernet_dcep_channel_type value. */
    uint32_t reliability; /**< Retransmissions or lifetime, by channel type. */
    uint16_t priority;    /**< Priority hint. */
} nethernet_data_channel_options;

/** @brief Registry state. */
typedef struct nethernet_data_channel_registry {
    const nethernet_allocator *allocator;       /**< Provider of channels. */
    nethernet_sctp_association *association;    /**< Transport. */
    nethernet_data_channel_callbacks callbacks; /**< Callbacks. */
    nethernet_data_channel *channels;           /**< Live channels. */
    size_t count;                               /**< Live channels. */
    size_t channel_limit;                       /**< Most live channels. */
    uint16_t next_stream;                       /**< Next stream to try for a local channel. */
} nethernet_data_channel_registry;

/**
 * @brief Prepares an empty registry.
 *
 * @param registry      Registry.
 * @param allocator     Provider of channels; must outlive the registry.
 * @param association   Association carrying the channels; must outlive the registry.
 * @param dtls_client   True on the DTLS client, which uses even streams; the server uses odd ones.
 * @param channel_limit Most live channels; further peer OPENs are refused with a stream reset.
 * @param callbacks     Callbacks; copied.
 */
void nethernet_data_channel_registry_init(nethernet_data_channel_registry *registry,
                                          const nethernet_allocator *allocator, nethernet_sctp_association *association,
                                          bool dtls_client, size_t channel_limit,
                                          const nethernet_data_channel_callbacks *callbacks);

/** @brief Frees every channel without callbacks. */
void nethernet_data_channel_registry_release(nethernet_data_channel_registry *registry);

/**
 * @brief Opens a channel by sending DATA_CHANNEL_OPEN; it may carry messages before the acknowledgement.
 *
 * @param registry    Registry.
 * @param options     Channel parameters.
 * @param now_ms      Current time.
 * @param out_channel Receives the channel in NETHERNET_DATA_CHANNEL_CONNECTING.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_LIMIT_REACHED,
 * NETHERNET_STATUS_OUT_OF_MEMORY
 *         or a status of nethernet_sctp_association_send().
 */
nethernet_status nethernet_data_channel_registry_open(nethernet_data_channel_registry *registry,
                                                      const nethernet_data_channel_options *options, uint64_t now_ms,
                                                      nethernet_data_channel **out_channel);

/**
 * @brief Sends one message gathered from several buffers.
 *
 * @param registry   Registry.
 * @param channel    Channel in NETHERNET_DATA_CHANNEL_CONNECTING or NETHERNET_DATA_CHANNEL_OPEN.
 * @param binary     Binary or text payload protocol.
 * @param parts      Message pieces; their total size must not be zero.
 * @param part_count Number of pieces.
 * @param now_ms     Current time.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_STATE or a status of nethernet_sctp_association_send_parts().
 */
nethernet_status nethernet_data_channel_registry_send_parts(nethernet_data_channel_registry *registry,
                                                            nethernet_data_channel *channel, bool binary,
                                                            const nethernet_sctp_payload_part *parts, size_t part_count,
                                                            uint64_t now_ms);

/**
 * @brief Closes a channel by resetting its stream; on_closed follows when the peer resets its side.
 *
 * When the association cannot reset streams the channel closes at once and on_closed runs before returning.
 *
 * @param registry Registry.
 * @param channel  Channel.
 * @param now_ms   Current time.
 */
void nethernet_data_channel_registry_close(nethernet_data_channel_registry *registry, nethernet_data_channel *channel,
                                           uint64_t now_ms);

/**
 * @brief Routes a message received by the association.
 *
 * @param registry Registry.
 * @param stream   Stream identifier.
 * @param ppid     Payload protocol identifier.
 * @param data     Message bytes.
 * @param size     Message size.
 * @param now_ms   Current time.
 */
void nethernet_data_channel_registry_receive(nethernet_data_channel_registry *registry, uint16_t stream, uint32_t ppid,
                                             const uint8_t *data, size_t size, uint64_t now_ms);

/**
 * @brief Handles a reset of incoming streams by the peer.
 *
 * @param registry Registry.
 * @param stream   Stream identifier or NETHERNET_SCTP_ALL_STREAMS.
 * @param now_ms   Current time.
 */
void nethernet_data_channel_registry_stream_reset(nethernet_data_channel_registry *registry, uint16_t stream,
                                                  uint64_t now_ms);

/** @brief Closes every channel after the association ended; on_closed runs for each. */
void nethernet_data_channel_registry_close_all(nethernet_data_channel_registry *registry);

/** @brief Returns the channel on a stream, or null. */
nethernet_data_channel *nethernet_data_channel_registry_find(const nethernet_data_channel_registry *registry,
                                                             uint16_t stream);

#endif /* NETHERNET_TRANSPORT_CHANNEL_DATA_CHANNEL_REGISTRY_H */
