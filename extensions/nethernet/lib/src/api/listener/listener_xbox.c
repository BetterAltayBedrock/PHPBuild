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
 * @file listener_xbox.c
 * @brief Xbox form of the listener: offers through the Minecraft signaling service and the published Xbox Live session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <stdio.h>
#include <string.h>

#include "api/listener/listener_record.h"
#include "api/session/reflexive_probe.h"
#include "api/session/relay_link.h"
#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"
#include "core/memory/allocation.h"
#include "security/crypto/secure_zero.h"
#include "signaling/xbox/service/xbox_session_publisher.h"
#include "signaling/xbox/service/xbox_signaling.h"

struct nethernet_listener_xbox {
    nethernet_xbox_signaling *signaling;         /**< Signaling connection. */
    nethernet_xbox_session_publisher *publisher; /**< Published session, or null. */
};

static void xbox_on_signal(void *context, const char *from, const char *network_id,
                           const nethernet_negotiation_signal *signal)
{
    nethernet_listener *listener = context;

    if (signal->kind != NETHERNET_NEGOTIATION_CONNECT_REQUEST) {
        const nethernet_address no_source = {.family = NETHERNET_ADDRESS_UNSPECIFIED};
        nethernet_listener_conversation_forward(listener, from, &no_source, signal);

        return;
    }

    if (nethernet_listener_conversation_known(listener, from, signal->connection_id) || listener->closing ||
        nethernet_bounded_length(from, NETHERNET_TEXT_LIMIT) > NETHERNET_LISTENER_PEER_LIMIT) {
        return;
    }

    nethernet_listener_offer offer = {
        .reply =
            {
                .form = NETHERNET_SIGNALING_XBOX,
                .exchange = NULL,
                .peer_id = 0,
                .connection_id = signal->connection_id,
                .peer_address = {0},
                .peer = {0},
            },
        .network_id = network_id[0] != '\0' ? network_id : from,
        .sdp = signal->data,
        .sdp_size = signal->data_size,
        .signaling_peer = {0},
    };

    if (NETHERNET_ARRAY_TEXT_COPY(offer.reply.peer, from)) {
        (void)nethernet_listener_process_offer(listener, &offer, false);
    }
}

static void xbox_send(nethernet_listener *listener, const nethernet_listener_reply *reply,
                      const nethernet_negotiation_kind kind, const char *data, const size_t size)
{
    const nethernet_negotiation_signal signal = {
        .kind = kind,
        .connection_id = reply->connection_id,
        .data = data,
        .data_size = size,
    };
    (void)nethernet_xbox_signaling_send(listener->xbox->signaling, reply->peer, &signal);
}

static void xbox_on_credentials(void *context, const nethernet_ice_servers *servers)
{
    nethernet_listener *listener = context;
    nethernet_ice_server_url urls[NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT];
    nethernet_relay_server relays[NETHERNET_RELAY_SERVER_LIMIT];
    const size_t count = nethernet_ice_servers_binding_urls(servers, urls, NETHERNET_REFLEXIVE_PROBE_SERVER_LIMIT);
    const size_t relay_count = nethernet_ice_servers_relays(servers, relays, NETHERNET_RELAY_SERVER_LIMIT);

    if ((count > 0 || relay_count > 0) && !listener->closing) {
        nethernet_listener_servers_share(listener, urls, count, relays, relay_count);
    }

    nethernet_secure_zero(relays, sizeof(relays));
}

void nethernet_listener_xbox_answer(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                    nethernet_session *session, const char *answer, const size_t answer_size,
                                    const char *candidates, const size_t candidates_size)
{
    /* Closed meanwhile: the worker of the session is closing it, and only that worker may touch it. */
    if (listener->xbox == NULL) {
        return;
    }

    xbox_send(listener, reply, NETHERNET_NEGOTIATION_CONNECT_RESPONSE, answer, answer_size);

    for (size_t start = 0; start < candidates_size;) {
        const char *line = candidates + start;
        const char *end = memchr(line, '\n', candidates_size - start);
        const size_t size = end != NULL ? (size_t)(end - line) : candidates_size - start;
        xbox_send(listener, reply, NETHERNET_NEGOTIATION_CANDIDATE_ADD, line, size);
        start += size + 1;
    }

    nethernet_listener_conversation_add(listener, reply->peer, &reply->peer_address, reply->connection_id, session);
}

void nethernet_listener_xbox_refuse(nethernet_listener *listener, const nethernet_listener_reply *reply,
                                    const uint16_t code)
{
    if (listener->xbox == NULL) {
        return;
    }

    char text[16];
    const int size = snprintf(text, sizeof(text), "%d", nethernet_listener_refusal_error(code));
    xbox_send(listener, reply, NETHERNET_NEGOTIATION_CONNECT_ERROR, text, (size_t)size);
}

static nethernet_xbox_world listener_xbox_world(const nethernet_listener *listener)
{
    const nethernet_endpoint_announcement *announcement = &listener->announcement;

    return (nethernet_xbox_world){
        .host_name = announcement->name,
        .world_name = announcement->level,
        .version = announcement->version,
        .protocol = announcement->protocol,
        .players = announcement->players,
        .max_players = announcement->max_players,
        .game_type = announcement->game_type,
        .network_id = listener->network_id,
        .joinability = listener->config.xbox_joinability,
        .signaling = listener->config.xbox_signaling,
    };
}

void nethernet_listener_xbox_announce(nethernet_listener *listener)
{
    if (listener->xbox != NULL && listener->xbox->publisher != NULL) {
        const nethernet_xbox_world world = listener_xbox_world(listener);
        nethernet_xbox_session_publisher_update(listener->xbox->publisher, &world);
    }
}

nethernet_status nethernet_listener_xbox_open(nethernet_listener *listener)
{
    char network_id[24];
    network_id[nethernet_decimal_format_u64(listener->network_id, network_id, sizeof(network_id) - 1)] = '\0';
    nethernet_listener_xbox *xbox =
        nethernet_allocate_zeroed(listener->allocator, sizeof(*xbox), _Alignof(nethernet_listener_xbox));

    if (xbox == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    static const nethernet_xbox_signaling_events events = {
        .on_connected = NULL,
        .on_signal = xbox_on_signal,
        .on_credentials = xbox_on_credentials,
    };
    nethernet_status status = nethernet_listener_conversations_open(listener, listener->slots[0].worker);

    if (status == NETHERNET_STATUS_OK) {
        status = nethernet_xbox_signaling_open(listener->config.xbox_account, listener->config.xbox_signaling,
                                               network_id, &events, listener, &xbox->signaling);
    }

    if (status == NETHERNET_STATUS_OK && listener->config.publish_xbox_session) {
        const nethernet_xbox_world world = listener_xbox_world(listener);
        status = nethernet_xbox_session_publisher_open(listener->config.xbox_account, &world, &xbox->publisher);
    }

    if (status != NETHERNET_STATUS_OK) {
        nethernet_xbox_signaling_close(xbox->signaling);
        nethernet_release(listener->allocator, xbox, sizeof(*xbox));

        return status;
    }

    listener->xbox = xbox;

    return NETHERNET_STATUS_OK;
}

void nethernet_listener_xbox_close(nethernet_listener *listener)
{
    nethernet_listener_xbox *xbox = listener->xbox;

    if (xbox == NULL) {
        return;
    }

    nethernet_xbox_session_publisher_close(xbox->publisher);
    nethernet_xbox_signaling_close(xbox->signaling);
    nethernet_release(listener->allocator, xbox, sizeof(*xbox));
    listener->xbox = NULL;
}
