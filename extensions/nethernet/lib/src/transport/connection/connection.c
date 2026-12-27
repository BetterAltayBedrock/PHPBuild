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
 * @file connection.c
 * @brief NetherNet connection: lifetime, descriptions, datagram routing, timers and sending.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/connection/connection_record.h"

#include <string.h>

#include "core/memory/allocation.h"
#include "security/crypto/random.h"
#include "transport/connection/segment_count.h"
#include "transport/sdp/sdp_candidate.h"
#include "transport/sdp/sdp_description.h"

/** @brief Pieces a message may be gathered from. */
#define NETHERNET_PART_LIMIT 16u

static bool connection_config_valid(const nethernet_connection_config *config)
{
    return config->dtls_profile != NULL && config->local_fingerprint != NULL && config->cookie_key != NULL &&
           config->send_buffer_limit > 0 && config->receive_buffer_limit > 0 && config->message_limit > 0 &&
           config->max_message_size > NETHERNET_SEGMENT_HEADER_SIZE;
}

static bool connection_callbacks_valid(const nethernet_connection_callbacks *callbacks)
{
    return callbacks->send_datagram != NULL && callbacks->on_open != NULL && callbacks->on_message != NULL &&
           callbacks->on_writable != NULL && callbacks->on_closed != NULL;
}

nethernet_status nethernet_connection_create(const nethernet_allocator *allocator,
                                             const nethernet_connection_config *config,
                                             const nethernet_connection_callbacks *callbacks,
                                             nethernet_connection **out_connection)
{
    if (out_connection == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_connection = NULL;

    if (!nethernet_allocator_is_valid(allocator) || config == NULL || callbacks == NULL ||
        !connection_config_valid(config) || !connection_callbacks_valid(callbacks)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_connection *connection =
        nethernet_allocate_zeroed(allocator, sizeof(*connection), _Alignof(nethernet_connection));

    if (connection == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    connection->allocator = allocator;
    connection->config = *config;
    connection->callbacks = *callbacks;
    connection->handshake_deadline = NETHERNET_NO_DEADLINE;
    connection->close_deadline = NETHERNET_NO_DEADLINE;
    nethernet_segment_reassembler_init(&connection->reassembler, allocator, config->message_limit);
    nethernet_status status = nethernet_ice_credentials_generate(&connection->credentials);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_random_u64(&connection->session_id);
        connection->session_id &= INT64_MAX;
    }

    if (status == NETHERNET_STATUS_OK) {
        const nethernet_ice_agent_callbacks ice_callbacks = nethernet_connection_ice_callbacks(connection);
        status = nethernet_ice_agent_create(allocator,
                                            config->offerer ? NETHERNET_ICE_ROLE_CONTROLLING
                                                            : NETHERNET_ICE_ROLE_CONTROLLED, &connection->credentials,
                                            config->local_priority, &ice_callbacks, &connection->ice);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_connection_destroy(connection);

        return status;
    }

    *out_connection = connection;

    return NETHERNET_STATUS_OK;
}

void nethernet_connection_destroy(nethernet_connection *connection)
{
    if (connection == NULL) {
        return;
    }

    if (connection->sctp != NULL) {
        nethernet_data_channel_registry_release(&connection->channels);
        nethernet_sctp_association_destroy(connection->sctp);
    }

    nethernet_dtls_transport_destroy(connection->dtls);
    nethernet_ice_agent_destroy(connection->ice);
    nethernet_segment_reassembler_release(&connection->reassembler);

    if (connection->early_datagram != NULL) {
        nethernet_release(connection->allocator, connection->early_datagram, NETHERNET_EARLY_DATAGRAM_LIMIT);
    }

    nethernet_release(connection->allocator, connection, sizeof(*connection));
}

nethernet_status nethernet_connection_describe(const nethernet_connection *connection,
                                               const nethernet_description *description, char *buffer,
                                               const size_t capacity, size_t *out_size)
{
    nethernet_sdp_setup setup = NETHERNET_SDP_SETUP_ACTPASS;

    if (!connection->config.offerer) {
        if (!connection->remote_applied) {
            return NETHERNET_STATUS_INVALID_STATE;
        }

        setup = connection->dtls_client ? NETHERNET_SDP_SETUP_ACTIVE : NETHERNET_SDP_SETUP_PASSIVE;
    }

    const nethernet_sdp_local_description local = {
        .session_id = connection->session_id,
        .credentials = &connection->credentials,
        .fingerprint = connection->config.local_fingerprint,
        .setup = setup,
        .mid = NETHERNET_SDP_MID_DATA,
        .max_message_size = connection->config.max_message_size,
        .identity = description->identity,
        .trickle = description->trickle,
        .candidates = description->candidates,
        .candidate_count = description->candidate_count,
    };

    return nethernet_sdp_description_write(&local, buffer, capacity, out_size);
}

static bool connection_choose_role(nethernet_connection *connection, const nethernet_sdp_setup remote)
{
    if (connection->config.offerer) {
        if (remote == NETHERNET_SDP_SETUP_ACTPASS) {
            return false;
        }

        connection->dtls_client = remote == NETHERNET_SDP_SETUP_PASSIVE;

        return true;
    }

    connection->dtls_client = remote != NETHERNET_SDP_SETUP_ACTIVE;

    return true;
}

static nethernet_status connection_read_credentials(const nethernet_sdp_description *description,
                                                    nethernet_ice_credentials *out)
{
    char ufrag[NETHERNET_ICE_UFRAG_LIMIT + 1];
    char password[NETHERNET_ICE_PASSWORD_LIMIT + 1];

    if (!nethernet_text_view_copy(description->ice_ufrag, ufrag, sizeof(ufrag)) ||
        !nethernet_text_view_copy(description->ice_password, password, sizeof(password))) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return nethernet_ice_credentials_set(ufrag, password, out) == NETHERNET_STATUS_OK ? NETHERNET_STATUS_OK
                                                                                      : NETHERNET_STATUS_MALFORMED;
}

nethernet_status nethernet_connection_apply_remote(nethernet_connection *connection, const char *text,
                                                   const size_t size, const uint64_t now_ms)
{
    nethernet_sdp_description description;
    nethernet_ice_credentials remote;

    if (connection->remote_applied || connection->phase == NETHERNET_CONNECTION_CLOSED) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    nethernet_status status = nethernet_sdp_description_parse(text, size, &description);

    if (status == NETHERNET_STATUS_OK) {
        status = connection_read_credentials(&description, &remote);
    }

    if (status != NETHERNET_STATUS_OK || !connection_choose_role(connection, description.setup)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    connection->now_ms = now_ms;
    connection->remote_message_limit = description.max_message_size;
    status = nethernet_connection_create_transport(connection, description.fingerprint);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_ice_agent_set_remote_credentials(connection->ice, &remote);
    }

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    for (size_t index = 0; index < description.candidate_count; ++index) {
        nethernet_ice_candidate candidate;

        if (nethernet_sdp_candidate_parse(description.candidates[index].data, description.candidates[index].size,
                                          &candidate) == NETHERNET_STATUS_OK) {
            nethernet_ice_agent_add_remote_candidate(connection->ice, &candidate);
        }
    }

    connection->remote_applied = true;
    connection->handshake_deadline = now_ms + connection->config.handshake_timeout_ms;

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_connection_add_candidate(nethernet_connection *connection, const char *text,
                                                    const size_t size)
{
    nethernet_ice_candidate candidate;

    if (!connection->remote_applied || connection->phase == NETHERNET_CONNECTION_CLOSED) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    if (nethernet_sdp_candidate_parse(text, size, &candidate) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return nethernet_ice_agent_add_remote_candidate(connection->ice, &candidate);
}

static void connection_keep_early(nethernet_connection *connection, const nethernet_ice_path path,
                                  const nethernet_address *source, const uint8_t *data, const size_t size)
{
    if (connection->early_datagram != NULL || size > NETHERNET_EARLY_DATAGRAM_LIMIT) {
        return;
    }

    connection->early_datagram = nethernet_allocate(connection->allocator, NETHERNET_EARLY_DATAGRAM_LIMIT, 1);

    if (connection->early_datagram != NULL) {
        memcpy(connection->early_datagram, data, size);
        connection->early_size = size;
        connection->early_source = *source;
        connection->early_path = path;
    }
}

void nethernet_connection_receive(nethernet_connection *connection, const nethernet_ice_path path,
                                  const nethernet_address *source, const uint8_t *data, const size_t size,
                                  const uint64_t now_ms)
{
    enum { stun_last = 3, dtls_first = 20, dtls_last = 63 };

    if (connection->phase == NETHERNET_CONNECTION_CLOSED || size == 0) {
        return;
    }

    connection->now_ms = now_ms;

    if (data[0] <= stun_last) {
        nethernet_ice_agent_receive(connection->ice, path, source, data, size, now_ms);
    } else if (data[0] >= dtls_first && data[0] <= dtls_last && connection->dtls != NULL) {
        if (connection->has_selected && path == connection->selected_path &&
            nethernet_address_equal(source, &connection->selected)) {
            nethernet_dtls_transport_receive(connection->dtls, data, size, now_ms);
        } else if (!connection->has_selected) {
            connection_keep_early(connection, path, source, data, size);
        }
    }
}

static uint64_t connection_earlier(const uint64_t left, const uint64_t right)
{
    return left < right ? left : right;
}

uint64_t nethernet_connection_poll(nethernet_connection *connection, const uint64_t now_ms)
{
    connection->now_ms = now_ms;

    if (connection->phase != NETHERNET_CONNECTION_CLOSED && now_ms >= connection->handshake_deadline) {
        nethernet_connection_finish(connection, connection->has_selected ? NETHERNET_CLOSE_HANDSHAKE_FAILED
                                                                         : NETHERNET_CLOSE_UNREACHABLE);
    }

    if (connection->phase != NETHERNET_CONNECTION_CLOSED && now_ms >= connection->close_deadline) {
        nethernet_connection_finish(connection, NETHERNET_CLOSE_LOCAL);
    }

    if (connection->phase == NETHERNET_CONNECTION_CLOSED) {
        return NETHERNET_NO_DEADLINE;
    }

    uint64_t next = connection_earlier(connection->handshake_deadline, connection->close_deadline);
    next = connection_earlier(next, nethernet_ice_agent_poll(connection->ice, now_ms));

    if (connection->phase != NETHERNET_CONNECTION_CLOSED && connection->dtls_started) {
        next = connection_earlier(next, nethernet_dtls_transport_poll(connection->dtls, now_ms));
    }

    if (connection->phase != NETHERNET_CONNECTION_CLOSED && connection->sctp != NULL) {
        next = connection_earlier(next, nethernet_sctp_association_poll(connection->sctp, now_ms));
    }

    return connection->phase == NETHERNET_CONNECTION_CLOSED ? NETHERNET_NO_DEADLINE : next;
}

static size_t connection_segment_payload(const nethernet_connection *connection)
{
    const uint32_t limit = connection->remote_message_limit;

    if (limit != 0 && limit - NETHERNET_SEGMENT_HEADER_SIZE < NETHERNET_SEGMENT_PAYLOAD_SIZE) {
        return limit - NETHERNET_SEGMENT_HEADER_SIZE;
    }

    return NETHERNET_SEGMENT_PAYLOAD_SIZE;
}

size_t nethernet_connection_message_limit(const nethernet_connection *connection,
                                          const nethernet_channel channel)
{
    if (channel == NETHERNET_CHANNEL_RELIABLE) {
        const size_t segments = (size_t)NETHERNET_SEGMENT_COUNT_LIMIT * connection_segment_payload(connection);

        return segments < connection->config.message_limit ? segments : connection->config.message_limit;
    }

    size_t limit = connection->config.max_message_size;

    if (connection->remote_message_limit != 0 && connection->remote_message_limit < limit) {
        limit = connection->remote_message_limit;
    }

    return limit - NETHERNET_SEGMENT_HEADER_SIZE;
}

static nethernet_status connection_send_reliable(nethernet_connection *connection,
                                                 const nethernet_sctp_payload_part *parts, const size_t part_count,
                                                 const size_t size, const uint64_t now_ms)
{
    const size_t payload_size = connection_segment_payload(connection);
    const uint32_t count = nethernet_segment_count(size, payload_size);

    if (count == 0 || size > connection->config.message_limit) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    if (size + count > nethernet_sctp_association_send_room(connection->sctp)) {
        nethernet_sctp_association_wait_for_room(connection->sctp);

        return NETHERNET_STATUS_WOULD_BLOCK;
    }

    size_t part = 0;
    size_t part_offset = 0;

    for (uint32_t index = 0; index < count; ++index) {
        uint8_t header = (uint8_t)(count - 1 - index);
        nethernet_sctp_payload_part segment[NETHERNET_PART_LIMIT + 1] = {{.data = &header, .size = 1}};
        size_t segment_parts = 1;
        size_t remaining =
            size - ((size_t)index * payload_size) < payload_size ? size - ((size_t)index * payload_size) : payload_size;

        while (remaining > 0 && part < part_count) {
            const size_t available = parts[part].size - part_offset;

            if (available == 0) {
                ++part;
                part_offset = 0;

                continue;
            }

            const size_t step = available < remaining ? available : remaining;
            segment[segment_parts++] =
                (nethernet_sctp_payload_part){.data = (const uint8_t *)parts[part].data + part_offset, .size = step};
            part_offset += step;
            remaining -= step;
        }

        const nethernet_status status = nethernet_data_channel_registry_send_parts(&connection->channels,
                                                                                   connection->reliable, true, segment,
                                                                                   segment_parts, now_ms);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }
    }

    return NETHERNET_STATUS_OK;
}

static nethernet_status connection_send_unreliable(nethernet_connection *connection,
                                                   const nethernet_sctp_payload_part *parts, const size_t part_count,
                                                   const size_t size, const uint64_t now_ms)
{
    static const uint8_t header = 0;

    if (size > nethernet_connection_message_limit(connection, NETHERNET_CHANNEL_UNRELIABLE)) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    nethernet_sctp_payload_part message[NETHERNET_PART_LIMIT + 1] = {{.data = &header, .size = 1}};

    if (part_count > 0) {
        memcpy(message + 1, parts, part_count * sizeof(*parts));
    }

    return nethernet_data_channel_registry_send_parts(&connection->channels, connection->unreliable, true, message,
                                                      part_count + 1, now_ms);
}

nethernet_status nethernet_connection_send(nethernet_connection *connection, const nethernet_channel channel,
                                           const nethernet_sctp_payload_part *parts, const size_t part_count,
                                           const uint64_t now_ms)
{
    if (connection->phase != NETHERNET_CONNECTION_OPEN) {
        return NETHERNET_STATUS_CLOSED;
    }

    if ((parts == NULL && part_count > 0) || part_count > NETHERNET_PART_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    size_t size = 0;

    for (size_t index = 0; index < part_count; ++index) {
        if (parts[index].data == NULL && parts[index].size > 0) {
            return NETHERNET_STATUS_INVALID_ARGUMENT;
        }

        size += parts[index].size;
    }

    connection->now_ms = now_ms;
    const nethernet_status status = channel == NETHERNET_CHANNEL_RELIABLE
                                    ? connection_send_reliable(connection, parts, part_count, size, now_ms)
                                    : connection_send_unreliable(connection, parts, part_count, size, now_ms);

    if (status == NETHERNET_STATUS_OK) {
        ++connection->metrics.messages_sent;
        connection->metrics.bytes_sent += size;
    }

    return status;
}

void nethernet_connection_close(nethernet_connection *connection, const uint64_t now_ms)
{
    connection->now_ms = now_ms;

    if (connection->phase == NETHERNET_CONNECTION_CLOSED || connection->phase == NETHERNET_CONNECTION_CLOSING) {
        return;
    }

    if (connection->phase == NETHERNET_CONNECTION_OPEN) {
        connection->phase = NETHERNET_CONNECTION_CLOSING;
        connection->close_deadline = now_ms + connection->config.close_timeout_ms;
        nethernet_sctp_association_shutdown(connection->sctp, now_ms);

        return;
    }

    nethernet_connection_finish(connection, NETHERNET_CLOSE_LOCAL);
}

void nethernet_connection_fail(nethernet_connection *connection, const nethernet_close_reason reason)
{
    nethernet_connection_finish(connection, reason);
}

void nethernet_connection_local_credentials(const nethernet_connection *connection,
                                            nethernet_ice_credentials *out)
{
    *out = connection->credentials;
}

nethernet_phase nethernet_connection_phase(const nethernet_connection *connection)
{
    return connection->phase;
}

nethernet_status nethernet_connection_add_path(nethernet_connection *connection, const nethernet_ice_path path,
                                               const uint32_t local_priority)
{
    return nethernet_ice_agent_add_path(connection->ice, path, local_priority);
}

void nethernet_connection_remove_path(nethernet_connection *connection, const nethernet_ice_path path)
{
    nethernet_ice_agent_remove_path(connection->ice, path);
}

const nethernet_address *nethernet_connection_remote_address(const nethernet_connection *connection)
{
    return connection->has_selected ? &connection->selected : NULL;
}

void nethernet_connection_read_metrics(const nethernet_connection *connection,
                                       nethernet_connection_metrics *out)
{
    *out = connection->metrics;

    out->segment_bytes = connection->reassembler.size;

    if (connection->sctp != NULL) {
        out->round_trip_ms = nethernet_sctp_association_round_trip_ms(connection->sctp);
        out->send_queue_bytes = nethernet_sctp_association_buffered_bytes(connection->sctp);
        nethernet_sctp_association_read_receive_counters(connection->sctp, &out->sctp);
    }
}
