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
 * @file listener_lan.c
 * @brief LAN form of the listener: discovery answers, offers by CONNECTREQUEST and trickled candidates.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "api/listener/listener_record.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"
#include "core/memory/allocation.h"
#include "platform/runtime/worker.h"
#include "signaling/lan/lan_server_data.h"
#include "signaling/lan/lan_signaling.h"

struct nethernet_listener_lan {
    nethernet_lan_signaling *signaling;
};

static void lan_on_signal(void *context, const uint64_t sender_id, const nethernet_address *source,
                          const nethernet_negotiation_signal *signal)
{
    nethernet_listener *listener = context;
    char peer[24];
    peer[nethernet_decimal_format_u64(sender_id, peer, sizeof(peer) - 1)] = '\0';

    if (signal->kind != NETHERNET_NEGOTIATION_CONNECT_REQUEST) {
        nethernet_listener_conversation_forward(listener, peer, source, signal);

        return;
    }

    if (nethernet_listener_conversation_known(listener, peer, signal->connection_id) || listener->closing) {
        return;
    }

    nethernet_listener_offer offer = {
        .reply =
            {
                .form = NETHERNET_SIGNALING_LAN,
                .exchange = NULL,
                .peer_id = sender_id,
                .connection_id = signal->connection_id,
                .peer_address = *source,
                .peer = {0},
            },
        .network_id = peer,
        .sdp = signal->data,
        .sdp_size = signal->data_size,
        .signaling_peer = *source,
    };

    if (NETHERNET_ARRAY_TEXT_COPY(offer.reply.peer, peer)) {
        (void)nethernet_listener_process_offer(listener, &offer, false);
    }
}

static void lan_send(nethernet_listener *listener, const nethernet_listener_reply *reply,
                     const nethernet_negotiation_kind kind, const char *data, const size_t size)
{
    const nethernet_negotiation_signal signal = {
        .kind = kind,
        .connection_id = reply->connection_id,
        .data = data,
        .data_size = size,
    };
    (void)nethernet_lan_signaling_send(listener->lan->signaling, reply->peer_id, &reply->peer_address, &signal);
}

void nethernet_listener_lan_answer(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                   nethernet_session *session, const char *answer, const size_t answer_size,
                                   const char *candidates, const size_t candidates_size)
{
    /* Closed meanwhile: the worker of the session is closing it, and only that worker may touch it. */
    if (listener->lan == NULL) {
        return;
    }

    lan_send(listener, reply, NETHERNET_NEGOTIATION_CONNECT_RESPONSE, answer, answer_size);

    for (size_t start = 0; start < candidates_size;) {
        const char *line = candidates + start;
        const char *end = memchr(line, '\n', candidates_size - start);
        const size_t size = end != NULL ? (size_t)(end - line) : candidates_size - start;
        lan_send(listener, reply, NETHERNET_NEGOTIATION_CANDIDATE_ADD, line, size);
        start += size + 1;
    }

    nethernet_listener_conversation_add(listener, reply->peer, &reply->peer_address, reply->connection_id, session);
}

void nethernet_listener_lan_refuse(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                   const uint16_t code)
{
    if (listener->lan == NULL) {
        return;
    }

    char text[16];
    const int size = snprintf(text, sizeof(text), "%d", nethernet_listener_refusal_error(code));
    lan_send(listener, reply, NETHERNET_NEGOTIATION_CONNECT_ERROR, text, (size_t)size);
}

void nethernet_listener_lan_announce(nethernet_listener *listener)
{
    if (listener->lan == NULL) {
        return;
    }

    const nethernet_endpoint_announcement *announcement = &listener->announcement;
    nethernet_lan_server_data data = {0};
    (void)snprintf(data.name, sizeof(data.name), "%s", announcement->name);
    (void)snprintf(data.version, sizeof(data.version), "%s", announcement->version);
    (void)snprintf(data.level, sizeof(data.level), "%s", announcement->level);
    data.protocol = announcement->protocol;
    data.players = announcement->players;
    data.max_players = announcement->max_players;
    data.game_type = announcement->game_type;
    data.accepts_online_auth = true;
    data.accepts_self_signed_auth = !listener->config.require_player_identity;
    data.connection_type = NETHERNET_LAN_CONNECTION_TYPE;
    uint8_t encoded[NETHERNET_LAN_SERVER_DATA_LIMIT];
    size_t size = 0;

    if (nethernet_lan_server_data_write(&data, encoded, sizeof(encoded), &size) == NETHERNET_STATUS_OK) {
        (void)nethernet_lan_signaling_set_server_data(listener->lan->signaling, encoded, size);
    }
}

nethernet_status nethernet_listener_lan_open(nethernet_listener *listener, nethernet_worker *worker)
{
    nethernet_listener_lan *lan = nethernet_allocate_zeroed(listener->allocator, sizeof(*lan),
                                                            _Alignof(nethernet_listener_lan));

    if (lan == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    static const nethernet_lan_signaling_events events = {.on_signal = lan_on_signal, .on_response = NULL};
    nethernet_status status = nethernet_listener_conversations_open(listener, worker);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_lan_signaling_open(worker, listener->allocator, &listener->config.lan_address,
                                              listener->network_id, &events, listener, &lan->signaling);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(listener->allocator, lan, sizeof(*lan));

        return status;
    }

    listener->lan = lan;
    nethernet_atomic_u64_store(&listener->lan_local, nethernet_lan_signaling_local_address(lan->signaling).port);
    nethernet_listener_lan_announce(listener);

    return NETHERNET_STATUS_OK;
}

void nethernet_listener_lan_close(nethernet_listener *listener)
{
    nethernet_listener_lan *lan = listener->lan;

    if (lan == NULL) {
        return;
    }

    nethernet_lan_signaling_close(lan->signaling);
    nethernet_release(listener->allocator, lan, sizeof(*lan));
    listener->lan = NULL;
}
