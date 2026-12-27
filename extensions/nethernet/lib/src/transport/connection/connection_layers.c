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
 * @file connection_layers.c
 * @brief NetherNet connection: wiring between ICE, DTLS, SCTP, the data channels and the application callbacks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "core/memory/allocation.h"
#include "transport/channel/dcep_message.h"
#include "transport/connection/connection_record.h"
#include "transport/connection/segment_count.h"

/* Channels a peer may hold open: the two of the game and room for others it opens. */
#define LAYERS_CHANNEL_LIMIT 4u

void nethernet_connection_finish(nethernet_connection *connection, const nethernet_close_reason reason)
{
    if (connection->reported) {
        return;
    }

    connection->phase = NETHERNET_CONNECTION_CLOSED;
    connection->reported = true;
    connection->handshake_deadline = NETHERNET_NO_DEADLINE;
    connection->close_deadline = NETHERNET_NO_DEADLINE;

    if (connection->sctp != NULL) {
        nethernet_sctp_association_abort(connection->sctp);
        nethernet_data_channel_registry_close_all(&connection->channels);
    }

    if (connection->dtls != NULL &&
        nethernet_dtls_transport_state(connection->dtls) == NETHERNET_DTLS_STATE_CONNECTED) {
        nethernet_dtls_transport_close(connection->dtls);
    }

    connection->reliable = NULL;
    connection->unreliable = NULL;
    connection->callbacks.on_closed(connection->callbacks.context, reason);
}

static void layers_ice_send(void *context, const nethernet_ice_path path, const nethernet_address *destination,
                            const uint8_t *data, const size_t size)
{
    const nethernet_connection *connection = context;
    connection->callbacks.send_datagram(connection->callbacks.context, path, destination, data, size);
}

static void layers_feed_early_datagram(nethernet_connection *connection)
{
    if (connection->early_datagram == NULL) {
        return;
    }

    uint8_t *datagram = connection->early_datagram;
    const size_t size = connection->early_size;
    connection->early_datagram = NULL;

    if (connection->early_path == connection->selected_path &&
        nethernet_address_equal(&connection->early_source, &connection->selected)) {
        nethernet_dtls_transport_receive(connection->dtls, datagram, size, connection->now_ms);
    }

    nethernet_release(connection->allocator, datagram, NETHERNET_EARLY_DATAGRAM_LIMIT);
}

static void layers_ice_state(void *context, const nethernet_ice_state state, const nethernet_ice_path path,
                             const nethernet_address *selected)
{
    nethernet_connection *connection = context;

    if (state == NETHERNET_ICE_STATE_FAILED) {
        nethernet_connection_finish(connection, connection->phase == NETHERNET_CONNECTION_CONNECTING
                                                          ? NETHERNET_CLOSE_UNREACHABLE
                                                          : NETHERNET_CLOSE_TIMED_OUT);

        return;
    }

    connection->selected = *selected;
    connection->selected_path = path;
    connection->has_selected = true;

    if (!connection->dtls_started && connection->dtls != NULL) {
        connection->dtls_started = true;
        nethernet_dtls_transport_start(connection->dtls, connection->now_ms);
        layers_feed_early_datagram(connection);
    }
}

nethernet_ice_agent_callbacks nethernet_connection_ice_callbacks(nethernet_connection *connection)
{
    return (nethernet_ice_agent_callbacks){.send = layers_ice_send, .on_state = layers_ice_state,
                                           .context = connection};
}

static void layers_dtls_send(void *context, const uint8_t *data, const size_t size)
{
    const nethernet_connection *connection = context;

    if (connection->has_selected) {
        connection->callbacks.send_datagram(connection->callbacks.context, connection->selected_path,
                                            &connection->selected, data, size);
    }
}

static void layers_dtls_data(void *context, const uint8_t *data, const size_t size)
{
    const nethernet_connection *connection = context;
    nethernet_sctp_association_receive(connection->sctp, data, size, connection->now_ms);
}

static void layers_dtls_state(void *context, const nethernet_dtls_state state, const nethernet_status reason)
{
    nethernet_connection *connection = context;

    switch (state) {
    case NETHERNET_DTLS_STATE_CONNECTED:
        nethernet_sctp_association_start(connection->sctp, connection->now_ms);

        break;
    case NETHERNET_DTLS_STATE_FAILED:
        nethernet_connection_finish(connection, reason == NETHERNET_STATUS_IDENTITY_REJECTED
                                                          ? NETHERNET_CLOSE_IDENTITY_REJECTED
                                                          : NETHERNET_CLOSE_HANDSHAKE_FAILED);

        break;
    case NETHERNET_DTLS_STATE_CLOSED:
        nethernet_connection_finish(connection,
                                    connection->phase == NETHERNET_CONNECTION_CLOSING ? NETHERNET_CLOSE_LOCAL
                                                                                      : NETHERNET_CLOSE_REMOTE);

        break;
    default:
        break;
    }
}

static void layers_sctp_send(void *context, const uint8_t *data, const size_t size)
{
    const nethernet_connection *connection = context;

    if (nethernet_dtls_transport_state(connection->dtls) == NETHERNET_DTLS_STATE_CONNECTED) {
        nethernet_dtls_transport_send(connection->dtls, data, size);
    }
}

static void layers_sctp_message(void *context, const uint16_t stream, const uint32_t ppid, const uint8_t *data,
                                const size_t size)
{
    nethernet_connection *connection = context;
    nethernet_data_channel_registry_receive(&connection->channels, stream, ppid, data, size, connection->now_ms);
}

static void layers_open_channel(nethernet_connection *connection, const char *label, const uint8_t type)
{
    const nethernet_data_channel_options options = {
        .label = label,
        .protocol = "",
        .channel_type = type,
        .reliability = 0,
        .priority = 0,
    };
    nethernet_data_channel *channel = NULL;

    if (nethernet_data_channel_registry_open(&connection->channels, &options, connection->now_ms, &channel) !=
        NETHERNET_STATUS_OK) {
        nethernet_connection_finish(connection, NETHERNET_CLOSE_OVERLOADED);
    }
}

static nethernet_close_reason layers_sctp_reason(const nethernet_connection *connection, const nethernet_status reason)
{
    switch (reason) {
    case NETHERNET_STATUS_OK:
        return connection->phase == NETHERNET_CONNECTION_CLOSING ? NETHERNET_CLOSE_LOCAL : NETHERNET_CLOSE_REMOTE;
    case NETHERNET_STATUS_CONNECTION_RESET:
        return NETHERNET_CLOSE_REMOTE;
    case NETHERNET_STATUS_TIMED_OUT:
        return connection->phase == NETHERNET_CONNECTION_CONNECTING ? NETHERNET_CLOSE_HANDSHAKE_FAILED
                                                                    : NETHERNET_CLOSE_TIMED_OUT;
    case NETHERNET_STATUS_OUT_OF_MEMORY:
        return NETHERNET_CLOSE_OVERLOADED;
    default:
        return NETHERNET_CLOSE_PROTOCOL_VIOLATION;
    }
}

static void layers_sctp_state(void *context, const nethernet_sctp_state state, const nethernet_status reason)
{
    nethernet_connection *connection = context;

    if (state == NETHERNET_SCTP_STATE_ESTABLISHED && connection->config.offerer) {
        layers_open_channel(connection, NETHERNET_RELIABLE_LABEL, NETHERNET_DCEP_RELIABLE);

        if (connection->phase == NETHERNET_CONNECTION_CONNECTING) {
            layers_open_channel(connection, NETHERNET_UNRELIABLE_LABEL,
                                NETHERNET_DCEP_PARTIAL_RELIABLE_REXMIT_UNORDERED);
        }
    } else if (state == NETHERNET_SCTP_STATE_CLOSED) {
        nethernet_connection_finish(connection, layers_sctp_reason(connection, reason));
    }
}

static void layers_sctp_stream_reset(void *context, const uint16_t stream)
{
    nethernet_connection *connection = context;
    nethernet_data_channel_registry_stream_reset(&connection->channels, stream, connection->now_ms);
}

static void layers_sctp_writable(void *context)
{
    const nethernet_connection *connection = context;

    if (connection->phase == NETHERNET_CONNECTION_OPEN) {
        connection->callbacks.on_writable(connection->callbacks.context);
    }
}

static void layers_channel_open(void *context, nethernet_data_channel *channel)
{
    nethernet_connection *connection = context;

    if (connection->reliable == NULL && nethernet_data_channel_label_equals(channel, NETHERNET_RELIABLE_LABEL)) {
        connection->reliable = channel;
    } else if (connection->unreliable == NULL &&
               nethernet_data_channel_label_equals(channel, NETHERNET_UNRELIABLE_LABEL)) {
        connection->unreliable = channel;
    } else {
        nethernet_data_channel_registry_close(&connection->channels, channel, connection->now_ms);

        return;
    }

    if (connection->reliable != NULL && connection->unreliable != NULL &&
        connection->phase == NETHERNET_CONNECTION_CONNECTING) {
        connection->phase = NETHERNET_CONNECTION_OPEN;
        connection->handshake_deadline = NETHERNET_NO_DEADLINE;
        connection->callbacks.on_open(connection->callbacks.context);
    }
}

static void layers_deliver(nethernet_connection *connection, const nethernet_channel channel, const uint8_t *data,
                           const size_t size)
{
    ++connection->metrics.messages_received;
    connection->metrics.bytes_received += size;
    connection->callbacks.on_message(connection->callbacks.context, channel, data, size);
}

static void layers_channel_message(void *context, nethernet_data_channel *channel, const bool binary,
                                   const uint8_t *data, const size_t size)
{
    nethernet_connection *connection = context;
    (void)binary;

    if (connection->phase != NETHERNET_CONNECTION_OPEN && connection->phase != NETHERNET_CONNECTION_CLOSING) {
        return;
    }

    if (channel == connection->unreliable) {
        if (size >= NETHERNET_SEGMENT_HEADER_SIZE && data[0] == 0) {
            layers_deliver(connection, NETHERNET_CHANNEL_UNRELIABLE, data + 1, size - 1);
        }

        return;
    }

    if (channel != connection->reliable) {
        return;
    }

    nethernet_segment_result result;

    ++connection->metrics.segments_received;
    const nethernet_status status = nethernet_segment_reassembler_accept(&connection->reassembler, data, size, &result);

    if (status == NETHERNET_STATUS_MALFORMED) {
        nethernet_connection_finish(connection, NETHERNET_CLOSE_PROTOCOL_VIOLATION);
    } else if (status != NETHERNET_STATUS_OK) {
        nethernet_connection_finish(connection, NETHERNET_CLOSE_OVERLOADED);
    } else if (result.complete) {
        layers_deliver(connection, NETHERNET_CHANNEL_RELIABLE, result.message, result.message_size);
        nethernet_segment_reassembler_trim(&connection->reassembler);
    }
}

static void layers_channel_closed(void *context, nethernet_data_channel *channel)
{
    nethernet_connection *connection = context;

    if (channel != connection->reliable && channel != connection->unreliable) {
        return;
    }

    connection->reliable = channel == connection->reliable ? NULL : connection->reliable;
    connection->unreliable = channel == connection->unreliable ? NULL : connection->unreliable;

    if (connection->phase == NETHERNET_CONNECTION_CONNECTING || connection->phase == NETHERNET_CONNECTION_OPEN) {
        nethernet_connection_finish(connection, NETHERNET_CLOSE_REMOTE);
    }
}

nethernet_status nethernet_connection_create_transport(nethernet_connection *connection,
                                                       const uint8_t remote_fingerprint[NETHERNET_SHA256_SIZE])
{
    const nethernet_connection_config *config = &connection->config;
    const nethernet_dtls_transport_callbacks dtls_callbacks = {
        .send = layers_dtls_send,
        .on_data = layers_dtls_data,
        .on_state = layers_dtls_state,
        .context = connection,
    };
    nethernet_status status = nethernet_dtls_transport_create(connection->allocator, config->dtls_profile,
                                                              connection->dtls_client ? NETHERNET_DTLS_ROLE_CLIENT
                                                                                      : NETHERNET_DTLS_ROLE_SERVER,
                                                              remote_fingerprint, &dtls_callbacks, &connection->dtls);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    size_t message_size = config->max_message_size;

    if (connection->remote_message_limit != 0 && connection->remote_message_limit < message_size) {
        message_size = connection->remote_message_limit;
    }

    const nethernet_sctp_config sctp_config = {
        .initiate = connection->dtls_client,
        .send_buffer_limit = config->send_buffer_limit,
        .receive_buffer_limit = config->receive_buffer_limit,
        .max_message_size = message_size,
        .max_incoming_size = config->max_message_size,
    };
    const nethernet_sctp_association_callbacks sctp_callbacks = {
        .send = layers_sctp_send,
        .on_message = layers_sctp_message,
        .on_state = layers_sctp_state,
        .on_stream_reset = layers_sctp_stream_reset,
        .on_writable = layers_sctp_writable,
        .context = connection,
    };
    status = nethernet_sctp_association_create(connection->allocator, config->cookie_key, &sctp_config, &sctp_callbacks,
                                               &connection->sctp);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_dtls_transport_destroy(connection->dtls);
        connection->dtls = NULL;

        return status;
    }

    const nethernet_data_channel_callbacks channel_callbacks = {
        .on_open = layers_channel_open,
        .on_message = layers_channel_message,
        .on_closed = layers_channel_closed,
        .context = connection,
    };
    nethernet_data_channel_registry_init(&connection->channels, connection->allocator, connection->sctp,
                                         connection->dtls_client, LAYERS_CHANNEL_LIMIT, &channel_callbacks);

    return NETHERNET_STATUS_OK;
}
