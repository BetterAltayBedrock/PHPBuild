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
 * @file data_channel_registry.c
 * @brief Data channels of one SCTP association.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/channel/data_channel_registry.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/memory/allocation.h"
#include "transport/channel/dcep_message.h"

static const nethernet_sctp_send_options control_options = {
    .unordered = false,
    .max_retransmissions = UINT16_MAX,
    .lifetime_ms = 0,
};

void nethernet_data_channel_registry_init(nethernet_data_channel_registry *registry,
                                          const nethernet_allocator *allocator, nethernet_sctp_association *association,
                                          const bool dtls_client, const size_t channel_limit,
                                          const nethernet_data_channel_callbacks *callbacks)
{
    *registry = (nethernet_data_channel_registry){
        .allocator = allocator,
        .association = association,
        .callbacks = *callbacks,
        .channel_limit = channel_limit,
        .next_stream = dtls_client ? 0 : 1,
    };
}

static void registry_free(nethernet_data_channel_registry *registry, nethernet_data_channel *channel)
{
    nethernet_release(registry->allocator, channel, sizeof(*channel) + channel->label_size);
}

void nethernet_data_channel_registry_release(nethernet_data_channel_registry *registry)
{
    while (registry->channels != NULL) {
        nethernet_data_channel *next = registry->channels->next;
        registry_free(registry, registry->channels);
        registry->channels = next;
    }

    registry->count = 0;
}

nethernet_data_channel *nethernet_data_channel_registry_find(const nethernet_data_channel_registry *registry,
                                                             const uint16_t stream)
{
    for (nethernet_data_channel *channel = registry->channels; channel != NULL; channel = channel->next) {
        if (channel->stream == stream) {
            return channel;
        }
    }

    return NULL;
}

static nethernet_data_channel *registry_create(nethernet_data_channel_registry *registry, const uint16_t stream,
                                               const nethernet_dcep_open *open)
{
    nethernet_data_channel *channel = nethernet_allocate(registry->allocator, sizeof(*channel) + open->label_size,
                                                         _Alignof(nethernet_data_channel));

    if (channel == NULL) {
        return NULL;
    }

    *channel = (nethernet_data_channel){
        .next = registry->channels,
        .stream = stream,
        .channel_type = open->channel_type,
        .reliability = open->reliability,
        .label_size = open->label_size,
    };

    if (open->label_size > 0) {
        memcpy(channel->label, open->label, open->label_size);
    }

    registry->channels = channel;
    ++registry->count;

    return channel;
}

static void registry_remove(nethernet_data_channel_registry *registry, nethernet_data_channel *channel)
{
    nethernet_data_channel **link = &registry->channels;

    while (*link != channel) {
        link = &(*link)->next;
    }

    *link = channel->next;
    --registry->count;
    channel->state = NETHERNET_DATA_CHANNEL_CLOSED;
    registry->callbacks.on_closed(registry->callbacks.context, channel);
    registry_free(registry, channel);
}

static bool registry_allocate_stream(nethernet_data_channel_registry *registry, uint16_t *out_stream)
{
    for (uint32_t attempt = 0; attempt < 32768; ++attempt) {
        const uint16_t stream = registry->next_stream;
        registry->next_stream = (uint16_t)(stream + 2 >= NETHERNET_SCTP_ALL_STREAMS ? stream % 2 : stream + 2);

        if (nethernet_data_channel_registry_find(registry, stream) == NULL) {
            *out_stream = stream;

            return true;
        }
    }

    return false;
}

nethernet_status nethernet_data_channel_registry_open(nethernet_data_channel_registry *registry,
                                                      const nethernet_data_channel_options *options,
                                                      const uint64_t now_ms, nethernet_data_channel **out_channel)
{
    *out_channel = NULL;

    if (options == NULL || options->label == NULL || !nethernet_dcep_channel_type_known(options->channel_type)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const char *protocol = options->protocol != NULL ? options->protocol : "";
    const nethernet_dcep_open open = {
        .channel_type = options->channel_type,
        .priority = options->priority,
        .reliability = options->reliability,
        .label = (const uint8_t *)options->label,
        .label_size = nethernet_bounded_length(options->label, NETHERNET_TEXT_LIMIT),
        .protocol = (const uint8_t *)protocol,
        .protocol_size = nethernet_bounded_length(protocol, NETHERNET_TEXT_LIMIT),
    };
    const size_t message_size = NETHERNET_DCEP_OPEN_HEADER_SIZE + open.label_size + open.protocol_size;
    uint16_t stream = 0;

    if (open.label_size > UINT16_MAX || open.protocol_size > UINT16_MAX) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (registry->count >= registry->channel_limit || !registry_allocate_stream(registry, &stream)) {
        return NETHERNET_STATUS_LIMIT_REACHED;
    }

    uint8_t *message = nethernet_allocate(registry->allocator, message_size, 1);
    nethernet_data_channel *channel = message != NULL ? registry_create(registry, stream, &open) : NULL;

    if (channel == NULL) {
        if (message != NULL) {
            nethernet_release(registry->allocator, message, message_size);
        }

        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    channel->local = true;
    channel->state = NETHERNET_DATA_CHANNEL_CONNECTING;
    nethernet_dcep_open_write(&open, message, message_size);
    const nethernet_status status = nethernet_sctp_association_send(registry->association, stream, NETHERNET_PPID_DCEP,
                                                                    message, message_size, &control_options, now_ms);
    nethernet_release(registry->allocator, message, message_size);

    if (status != NETHERNET_STATUS_OK) {
        registry->channels = channel->next;
        --registry->count;
        registry_free(registry, channel);

        return status;
    }

    *out_channel = channel;

    return NETHERNET_STATUS_OK;
}

static nethernet_sctp_send_options registry_options(const nethernet_data_channel *channel)
{
    nethernet_sctp_send_options options = {
        .unordered = nethernet_dcep_channel_type_unordered(channel->channel_type) &&
                     channel->state == NETHERNET_DATA_CHANNEL_OPEN,
        .max_retransmissions = UINT16_MAX,
        .lifetime_ms = 0,
    };

    switch (channel->channel_type & ~NETHERNET_DCEP_FLAG_UNORDERED) {
    case NETHERNET_DCEP_PARTIAL_RELIABLE_REXMIT:
        options.max_retransmissions =
            (uint16_t)(channel->reliability < UINT16_MAX ? channel->reliability : UINT16_MAX - 1);

        break;
    case NETHERNET_DCEP_PARTIAL_RELIABLE_TIMED:
        options.lifetime_ms = channel->reliability > 0 ? channel->reliability : 1;

        break;
    default:
        break;
    }

    return options;
}

nethernet_status nethernet_data_channel_registry_send_parts(nethernet_data_channel_registry *registry,
                                                            nethernet_data_channel *channel, const bool binary,
                                                            const nethernet_sctp_payload_part *parts,
                                                            const size_t part_count, const uint64_t now_ms)
{
    if (channel->state != NETHERNET_DATA_CHANNEL_CONNECTING && channel->state != NETHERNET_DATA_CHANNEL_OPEN) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    const nethernet_sctp_send_options options = registry_options(channel);

    return nethernet_sctp_association_send_parts(registry->association, channel->stream,
                                                 binary ? NETHERNET_PPID_BINARY : NETHERNET_PPID_STRING, parts,
                                                 part_count, &options, now_ms);
}

void nethernet_data_channel_registry_close(nethernet_data_channel_registry *registry, nethernet_data_channel *channel,
                                           const uint64_t now_ms)
{
    if (channel->state == NETHERNET_DATA_CHANNEL_CLOSING || channel->state == NETHERNET_DATA_CHANNEL_CLOSED) {
        return;
    }

    channel->state = NETHERNET_DATA_CHANNEL_CLOSING;
    channel->reset_requested = true;

    if (nethernet_sctp_association_reset_stream(registry->association, channel->stream, now_ms) !=
        NETHERNET_STATUS_OK) {
        registry_remove(registry, channel);
    }
}

static void registry_mark_open(nethernet_data_channel_registry *registry, nethernet_data_channel *channel)
{
    if (channel->state == NETHERNET_DATA_CHANNEL_CONNECTING) {
        channel->state = NETHERNET_DATA_CHANNEL_OPEN;
        registry->callbacks.on_open(registry->callbacks.context, channel);
    }
}

static void registry_on_open(nethernet_data_channel_registry *registry, const uint16_t stream, const uint8_t *data,
                             const size_t size, const uint64_t now_ms)
{
    static const uint8_t acknowledgement = NETHERNET_DCEP_MESSAGE_ACK;
    nethernet_dcep_open open;

    if (nethernet_data_channel_registry_find(registry, stream) != NULL ||
        nethernet_dcep_open_parse(data, size, &open) != NETHERNET_STATUS_OK) {
        return;
    }

    nethernet_data_channel *channel =
        registry->count < registry->channel_limit ? registry_create(registry, stream, &open) : NULL;

    if (channel == NULL) {
        nethernet_sctp_association_reset_stream(registry->association, stream, now_ms);

        return;
    }

    channel->state = NETHERNET_DATA_CHANNEL_OPEN;
    nethernet_sctp_association_send(registry->association, stream, NETHERNET_PPID_DCEP, &acknowledgement, 1,
                                    &control_options, now_ms);
    registry->callbacks.on_open(registry->callbacks.context, channel);
}

void nethernet_data_channel_registry_receive(nethernet_data_channel_registry *registry, const uint16_t stream,
                                             const uint32_t ppid, const uint8_t *data, const size_t size,
                                             const uint64_t now_ms)
{
    if (ppid == NETHERNET_PPID_DCEP) {
        if (size > 0 && data[0] == NETHERNET_DCEP_MESSAGE_OPEN) {
            registry_on_open(registry, stream, data, size, now_ms);
        } else if (size == 1 && data[0] == NETHERNET_DCEP_MESSAGE_ACK) {
            nethernet_data_channel *channel = nethernet_data_channel_registry_find(registry, stream);

            if (channel != NULL) {
                registry_mark_open(registry, channel);
            }
        }

        return;
    }

    nethernet_data_channel *channel = nethernet_data_channel_registry_find(registry, stream);

    if (channel == NULL || channel->state == NETHERNET_DATA_CHANNEL_CLOSED) {
        return;
    }

    /* Data from the peer proves it processed the OPEN even if the ACK is still on its way. */
    registry_mark_open(registry, channel);
    const nethernet_data_channel_callbacks *callbacks = &registry->callbacks;

    switch (ppid) {
    case NETHERNET_PPID_STRING:
    case NETHERNET_PPID_BINARY:
        callbacks->on_message(callbacks->context, channel, ppid == NETHERNET_PPID_BINARY, data, size);

        break;
    case NETHERNET_PPID_STRING_EMPTY:
    case NETHERNET_PPID_BINARY_EMPTY:
        callbacks->on_message(callbacks->context, channel, ppid == NETHERNET_PPID_BINARY_EMPTY, data, 0);

        break;
    default:
        break;
    }
}

static void registry_reset_one(nethernet_data_channel_registry *registry, nethernet_data_channel *channel,
                               const uint64_t now_ms)
{
    if (!channel->reset_requested) {
        channel->reset_requested = true;
        channel->state = NETHERNET_DATA_CHANNEL_CLOSING;
        nethernet_sctp_association_reset_stream(registry->association, channel->stream, now_ms);
    }

    registry_remove(registry, channel);
}

void nethernet_data_channel_registry_stream_reset(nethernet_data_channel_registry *registry, const uint16_t stream,
                                                  const uint64_t now_ms)
{
    if (stream != NETHERNET_SCTP_ALL_STREAMS) {
        nethernet_data_channel *channel = nethernet_data_channel_registry_find(registry, stream);

        if (channel != NULL) {
            registry_reset_one(registry, channel, now_ms);
        }

        return;
    }

    while (registry->channels != NULL) {
        registry_reset_one(registry, registry->channels, now_ms);
    }
}

void nethernet_data_channel_registry_close_all(nethernet_data_channel_registry *registry)
{
    while (registry->channels != NULL) {
        registry_remove(registry, registry->channels);
    }
}
