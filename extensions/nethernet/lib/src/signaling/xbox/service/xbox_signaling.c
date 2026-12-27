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
 * @file xbox_signaling.c
 * @brief Connection to the Minecraft signaling service, JSON-RPC or WebSocket, kept open with pings and reconnects.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/service/xbox_signaling.h"

#include <stdio.h>
#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/random_uuid.h"
#include "signaling/xbox/service/xbox_messaging_message.h"
#include "web/http/http_names.h"
#include "web/websocket/websocket_client.h"

#define SIGNALING_VALUE_SERVER "Server"

/* Paths of the two protocols under the address of the signaling service. */
#define SIGNALING_PATH_WEBSOCKET "%.*s/ws/v1.0/signaling/%s"
#define SIGNALING_PATH_JSON_RPC  "%.*s/ws/v1.0/messaging/connect"

/* Relay credentials are asked again this long before they expire, and never more often than the floor. */
#define SIGNALING_CREDENTIALS_MARGIN_S 60
#define SIGNALING_CREDENTIALS_FLOOR_S  30

/* Longest wait before asking again, whatever validity the service states. */
#define SIGNALING_CREDENTIALS_CEILING_S 86400

/* Room of a call around its inner message. */
#define SIGNALING_CALL_OVERHEAD 512U

struct nethernet_xbox_signaling {
    nethernet_xbox_account *account;
    nethernet_xbox_signaling_events events;
    void *context;
    nethernet_xbox_signaling_protocol protocol;
    char network_id[NETHERNET_SIGNALING_PEER_LIMIT + 1];
    nethernet_websocket_client *client;
    bool connected;
    bool closing;
    bool released;
    unsigned dispatching;
    nethernet_timer ping_timer;
    nethernet_timer reconnect_timer;
    nethernet_timer credentials_timer;
    uint32_t retry_ms;
    int64_t next_call;
    int64_t credentials_call;
    nethernet_xbox_account_watcher watcher;
    nethernet_ice_servers servers;
    char signal_text[NETHERNET_XBOX_SIGNALING_MESSAGE_LIMIT * 2];
    char formatted[NETHERNET_XBOX_SIGNALING_MESSAGE_LIMIT / 4];
    char inner[NETHERNET_XBOX_SIGNALING_MESSAGE_LIMIT / 2];
    char outgoing[NETHERNET_XBOX_SIGNALING_MESSAGE_LIMIT + SIGNALING_CALL_OVERHEAD];
};

static void signaling_connect(nethernet_xbox_signaling *signaling);

static nethernet_timer_wheel *signaling_timers(const nethernet_xbox_signaling *signaling)
{
    return nethernet_worker_timers(signaling->account->worker);
}

static void signaling_schedule_reconnect(nethernet_xbox_signaling *signaling)
{
    nethernet_timer_wheel_cancel(signaling_timers(signaling), &signaling->reconnect_timer);
    nethernet_timer_wheel_arm(signaling_timers(signaling), &signaling->reconnect_timer,
                              nethernet_monotonic_clock_now_ms() + signaling->retry_ms);
    signaling->retry_ms =
        signaling->retry_ms >= NETHERNET_XBOX_RETRY_MAX_MS / 2 ? NETHERNET_XBOX_RETRY_MAX_MS : signaling->retry_ms * 2;
}

static void signaling_free(nethernet_xbox_signaling *signaling)
{
    nethernet_xbox_account *account = signaling->account;
    nethernet_release(account->allocator, signaling, sizeof(*signaling));
    nethernet_xbox_account_release(account);
}

static nethernet_status signaling_send_text(const nethernet_xbox_signaling *signaling, const char *text,
                                            const size_t size)
{
    if (size == 0) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    if (signaling->client == NULL) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    return nethernet_websocket_client_send(signaling->client, NETHERNET_WEBSOCKET_TEXT, text, size);
}

/* Sends an inner message of @c inner to a player. */
static nethernet_status signaling_send_inner(nethernet_xbox_signaling *signaling, const char *to,
                                             const size_t inner_size)
{
    char message_id[NETHERNET_UUID_TEXT_SIZE];

    if (inner_size == 0) {
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    }

    const nethernet_status status = nethernet_random_uuid(message_id, false);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    return signaling_send_text(signaling, signaling->outgoing,
                               nethernet_messaging_send_write(signaling->next_call++, to, message_id, signaling->inner,
                                                              inner_size, signaling->outgoing,
                                                              sizeof(signaling->outgoing)));
}

static void signaling_request_credentials(nethernet_xbox_signaling *signaling)
{
    char call[128];
    signaling->credentials_call = signaling->next_call++;
    (void)signaling_send_text(signaling, call,
                              nethernet_messaging_call_write(signaling->credentials_call,
                                                             NETHERNET_MESSAGING_METHOD_TURN_AUTH, call, sizeof(call)));
}

static void signaling_on_open(void *context)
{
    nethernet_xbox_signaling *signaling = context;
    signaling->connected = true;
    signaling->retry_ms = NETHERNET_XBOX_RETRY_MIN_MS;
    nethernet_timer_wheel_arm(signaling_timers(signaling), &signaling->ping_timer,
                              nethernet_monotonic_clock_now_ms() + NETHERNET_XBOX_SIGNALING_PING_MS);

    if (signaling->protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC) {
        signaling_request_credentials(signaling);
    }

    if (signaling->events.on_connected != NULL) {
        signaling->events.on_connected(signaling->context);
    }
}

static void signaling_on_websocket_message(nethernet_xbox_signaling *signaling, const char *text, const size_t size)
{
    nethernet_signaling_message message;
    nethernet_negotiation_signal signal;

    if (nethernet_signaling_message_read(text, size, signaling->signal_text, sizeof(signaling->signal_text),
                                         &message) != NETHERNET_STATUS_OK) {
        return;
    }

    if (message.type == NETHERNET_SIGNALING_MESSAGE_SIGNAL && message.from[0] != '\0' &&
        nethernet_negotiation_signal_parse(message.text, message.text_size, &signal) == NETHERNET_STATUS_OK) {
        signaling->events.on_signal(signaling->context, message.from, message.from, &signal);
    } else if (message.type == NETHERNET_SIGNALING_MESSAGE_CREDENTIALS &&
    strcmp(message.from, SIGNALING_VALUE_SERVER) == 0 &&
    nethernet_ice_servers_read(message.text, message.text_size, &signaling->servers) == NETHERNET_STATUS_OK &&
    signaling->events.on_credentials != NULL) {
        signaling->events.on_credentials(signaling->context, &signaling->servers);
    }
}

/* Keeps the credentials of an answer and asks again shortly before they expire. */
static void signaling_on_credentials(nethernet_xbox_signaling *signaling, const nethernet_messaging_frame *frame)
{
    signaling->credentials_call = 0;

    if (frame->kind != NETHERNET_MESSAGING_FRAME_RESULT ||
        nethernet_ice_servers_read_value(&frame->document, frame->result, &signaling->servers) != NETHERNET_STATUS_OK) {
        NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(signaling->account->runtime, NETHERNET_LOG_XBOX),
                             NETHERNET_LOG_LEVEL_WARNING, "relay credentials were refused",
                             NETHERNET_LOG_INTEGER(NETHERNET_FIELD_CODE, frame->error_code));

        return;
    }

    const int64_t expires_in_s = signaling->servers.expires_in_s;
    const int64_t refresh_s = expires_in_s > SIGNALING_CREDENTIALS_MARGIN_S + SIGNALING_CREDENTIALS_FLOOR_S
                                  ? expires_in_s - SIGNALING_CREDENTIALS_MARGIN_S
                                  : SIGNALING_CREDENTIALS_FLOOR_S;
    const uint64_t refresh_ms =
        (uint64_t)(refresh_s < SIGNALING_CREDENTIALS_CEILING_S ? refresh_s : SIGNALING_CREDENTIALS_CEILING_S) * 1000U;
    nethernet_timer_wheel_cancel(signaling_timers(signaling), &signaling->credentials_timer);
    nethernet_timer_wheel_arm(signaling_timers(signaling), &signaling->credentials_timer,
                              nethernet_monotonic_clock_now_ms() + refresh_ms);

    if (signaling->events.on_credentials != NULL) {
        signaling->events.on_credentials(signaling->context, &signaling->servers);
    }
}

static void signaling_on_envelope(nethernet_xbox_signaling *signaling, const nethernet_messaging_envelope *envelope)
{
    nethernet_negotiation_signal signal;

    switch (envelope->kind) {
    case NETHERNET_MESSAGING_INNER_SIGNAL:
        if (envelope->from[0] == '\0' ||
            nethernet_negotiation_signal_parse(envelope->signal, envelope->signal_size, &signal) !=
            NETHERNET_STATUS_OK) {
            return;
        }

        if (envelope->id[0] != '\0') {
            (void)signaling_send_inner(
                signaling, envelope->from,
                nethernet_messaging_delivery_write(envelope->id, signaling->inner, sizeof(signaling->inner)));
        }

        signaling->events.on_signal(signaling->context, envelope->from, envelope->network_id, &signal);

        return;
    case NETHERNET_MESSAGING_INNER_ERROR:
        NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(signaling->account->runtime, NETHERNET_LOG_XBOX),
                             NETHERNET_LOG_LEVEL_INFO, "a signal was not delivered",
                             NETHERNET_LOG_INTEGER(NETHERNET_FIELD_CODE, envelope->error_code));

        return;
    case NETHERNET_MESSAGING_INNER_DELIVERED:
    case NETHERNET_MESSAGING_INNER_UNKNOWN:
    default:
        return;
    }
}

/* The service answered a call of this client: the credentials, or a call whose failure is worth a line. */
static void signaling_on_answer(nethernet_xbox_signaling *signaling, const nethernet_messaging_frame *frame)
{
    if (signaling->credentials_call != 0 && frame->id.number == signaling->credentials_call) {
        signaling_on_credentials(signaling, frame);

        return;
    }

    if (frame->kind == NETHERNET_MESSAGING_FRAME_ERROR) {
        NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(signaling->account->runtime, NETHERNET_LOG_XBOX),
                             NETHERNET_LOG_LEVEL_INFO, "the signaling service refused a call",
                             NETHERNET_LOG_INTEGER(NETHERNET_FIELD_CODE, frame->error_code));
    }
}

static void signaling_on_json_rpc_message(nethernet_xbox_signaling *signaling, const char *text, const size_t size)
{
    nethernet_messaging_frame frame;
    nethernet_messaging_envelope envelope;
    char reply[NETHERNET_MESSAGING_ID_LIMIT + 128];

    if (nethernet_messaging_frame_read(text, size, &frame) != NETHERNET_STATUS_OK) {
        return;
    }

    if (frame.kind == NETHERNET_MESSAGING_FRAME_RESULT || frame.kind == NETHERNET_MESSAGING_FRAME_ERROR) {
        signaling_on_answer(signaling, &frame);

        return;
    }

    /* The reply goes first: a receiver may close the connection, and the service waits for the reply. */
    if (frame.id.present) {
        (void)signaling_send_text(signaling, reply,
                                  nethernet_messaging_reply_write(&frame.id,
                                                                  frame.kind != NETHERNET_MESSAGING_FRAME_UNKNOWN,
                                                                  reply, sizeof(reply)));
    }

    const size_t count = nethernet_messaging_envelope_count(&frame);

    for (size_t position = 0; position < count && !signaling->closing; ++position) {
        if (nethernet_messaging_envelope_read(&frame, position, signaling->signal_text, sizeof(signaling->signal_text),
                                              &envelope) == NETHERNET_STATUS_OK) {
            signaling_on_envelope(signaling, &envelope);
        }
    }
}

static void signaling_on_message(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                                 const size_t size)
{
    nethernet_xbox_signaling *signaling = context;
    (void)opcode;
    ++signaling->dispatching;

    if (signaling->protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC) {
        signaling_on_json_rpc_message(signaling, (const char *)data, size);
    } else {
        signaling_on_websocket_message(signaling, (const char *)data, size);
    }

    /* A receiver may have closed the connection; its memory lasts until the message is handled. */
    if (--signaling->dispatching == 0 && signaling->released) {
        signaling_free(signaling);
    }
}

static void signaling_on_closed(void *context, const nethernet_status reason, const uint16_t close_code)
{
    (void)close_code;
    nethernet_xbox_signaling *signaling = context;
    NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(signaling->account->runtime, NETHERNET_LOG_XBOX),
                         NETHERNET_LOG_LEVEL_INFO, "signaling connection ended",
                         NETHERNET_LOG_STRING(NETHERNET_FIELD_REASON, nethernet_status_name(reason)));
    signaling->client = NULL;
    signaling->connected = false;
    signaling->credentials_call = 0;
    nethernet_timer_wheel_cancel(signaling_timers(signaling), &signaling->ping_timer);
    nethernet_timer_wheel_cancel(signaling_timers(signaling), &signaling->credentials_timer);
    signaling_schedule_reconnect(signaling);
}

static const nethernet_websocket_client_events signaling_client_events = {
    .on_open = signaling_on_open,
    .on_message = signaling_on_message,
    .on_closed = signaling_on_closed,
};

static void signaling_connect(nethernet_xbox_signaling *signaling)
{
    nethernet_xbox_account *account = signaling->account;
    char url[NETHERNET_XBOX_URL_LIMIT + 128];
    char headers[NETHERNET_XBOX_SECRET_LIMIT + 64];

    if (signaling->client != NULL || signaling->closing || !nethernet_xbox_account_is_ready(account)) {
        return;
    }

    const char *base = account->signaling_service;
    size_t base_size = NETHERNET_ARRAY_TEXT_LENGTH(account->signaling_service);
    base_size -= base_size > 0 && base[base_size - 1] == '/' ? 1 : 0;

    const int url_size = signaling->protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC
                             ? snprintf(url, sizeof(url), SIGNALING_PATH_JSON_RPC, (int)base_size, base)
                             : snprintf(url, sizeof(url), SIGNALING_PATH_WEBSOCKET, (int)base_size, base,
                                        signaling->network_id);
    const int headers_size =
        snprintf(headers, sizeof(headers), NETHERNET_HTTP_AUTHORIZATION_FORMAT, account->minecraft.authorization);
    const nethernet_websocket_client_setup setup = {
        .url = url,
        .subprotocol = NULL,
        .headers = headers,
        .tls = account->tls,
        .message_limit = NETHERNET_XBOX_SIGNALING_MESSAGE_LIMIT,
        .connect_timeout_ms = account->request_timeout_ms,
    };

    if (!nethernet_format_fits(url_size, sizeof(url)) || !nethernet_format_fits(headers_size, sizeof(headers)) ||
        nethernet_websocket_client_connect(nethernet_runtime_name_resolver(account->runtime), account->worker,
                                           account->allocator, &setup, &signaling_client_events, signaling,
                                           &signaling->client) != NETHERNET_STATUS_OK) {
        signaling_schedule_reconnect(signaling);
    }
}

static void signaling_ping(nethernet_timer *timer, void *context)
{
    nethernet_xbox_signaling *signaling = context;
    char ping[128];

    if (signaling->client == NULL || !signaling->connected) {
        return;
    }

    const size_t size =
        signaling->protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC
            ? nethernet_messaging_call_write(signaling->next_call++, NETHERNET_MESSAGING_METHOD_PING, ping,
                                             sizeof(ping))
            : nethernet_signaling_message_write(NETHERNET_SIGNALING_MESSAGE_PING, NULL, NULL, 0, NULL, ping,
                                                sizeof(ping));
    (void)signaling_send_text(signaling, ping, size);
    nethernet_timer_wheel_arm(signaling_timers(signaling), timer,
                              nethernet_monotonic_clock_now_ms() + NETHERNET_XBOX_SIGNALING_PING_MS);
}

static void signaling_refresh_credentials(nethernet_timer *timer, void *context)
{
    nethernet_xbox_signaling *signaling = context;
    (void)timer;

    if (signaling->client != NULL && signaling->connected) {
        signaling_request_credentials(signaling);
    }
}

static void signaling_reconnect(nethernet_timer *timer, void *context)
{
    (void)timer;
    signaling_connect(context);
}

static void signaling_on_tokens(void *context)
{
    signaling_connect(context);
}

nethernet_status nethernet_xbox_signaling_open(nethernet_xbox_account *account,
                                               const nethernet_xbox_signaling_protocol protocol, const char *network_id,
                                               const nethernet_xbox_signaling_events *events, void *context,
                                               nethernet_xbox_signaling **out_signaling)
{
    *out_signaling = NULL;

    if (account == NULL || network_id == NULL || nethernet_bounded_length(network_id, NETHERNET_TEXT_LIMIT) == 0 ||
        nethernet_bounded_length(network_id, NETHERNET_TEXT_LIMIT) > NETHERNET_SIGNALING_PEER_LIMIT || events == NULL ||
        events->on_signal == NULL ||
        (protocol != NETHERNET_XBOX_SIGNALING_JSON_RPC && protocol != NETHERNET_XBOX_SIGNALING_WEBSOCKET)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_xbox_signaling *signaling =
        nethernet_allocate_zeroed(account->allocator, sizeof(*signaling), _Alignof(nethernet_xbox_signaling));

    if (signaling == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    if (!NETHERNET_ARRAY_TEXT_COPY(signaling->network_id, network_id)) {
        nethernet_release(account->allocator, signaling, sizeof(*signaling));

        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    signaling->account = account;
    signaling->events = *events;
    signaling->context = context;
    signaling->protocol = protocol;
    signaling->next_call = 1;
    signaling->retry_ms = NETHERNET_XBOX_RETRY_MIN_MS;
    nethernet_timer_init(&signaling->ping_timer, signaling_ping, signaling);
    nethernet_timer_init(&signaling->reconnect_timer, signaling_reconnect, signaling);
    nethernet_timer_init(&signaling->credentials_timer, signaling_refresh_credentials, signaling);
    signaling->watcher =
        (nethernet_xbox_account_watcher){.next = NULL, .on_tokens = signaling_on_tokens, .context = signaling};
    nethernet_xbox_account_retain(account);
    nethernet_xbox_account_watch(account, &signaling->watcher);
    signaling_connect(signaling);
    *out_signaling = signaling;

    return NETHERNET_STATUS_OK;
}

void nethernet_xbox_signaling_close(nethernet_xbox_signaling *signaling)
{
    if (signaling == NULL) {
        return;
    }

    nethernet_xbox_account *account = signaling->account;
    signaling->closing = true;
    nethernet_xbox_account_unwatch(account, &signaling->watcher);
    nethernet_timer_wheel_cancel(signaling_timers(signaling), &signaling->ping_timer);
    nethernet_timer_wheel_cancel(signaling_timers(signaling), &signaling->reconnect_timer);
    nethernet_timer_wheel_cancel(signaling_timers(signaling), &signaling->credentials_timer);
    nethernet_websocket_client_close(signaling->client);
    signaling->client = NULL;
    signaling->connected = false;

    if (signaling->dispatching > 0) {
        signaling->released = true;
    } else {
        signaling_free(signaling);
    }
}

nethernet_status nethernet_xbox_signaling_send(nethernet_xbox_signaling *signaling, const char *to,
                                               const nethernet_negotiation_signal *signal)
{
    char *text = signaling->formatted;
    char message_id[NETHERNET_UUID_TEXT_SIZE];
    size_t text_size = 0;

    if (signaling->client == NULL || !signaling->connected) {
        return NETHERNET_STATUS_INVALID_STATE;
    }

    nethernet_status status = nethernet_negotiation_signal_format(signal, text, sizeof(signaling->formatted),
                                                                  &text_size);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    if (signaling->protocol == NETHERNET_XBOX_SIGNALING_JSON_RPC) {
        return signaling_send_inner(signaling, to,
                                    nethernet_messaging_signal_write(signaling->network_id, text, text_size,
                                                                     signaling->inner, sizeof(signaling->inner)));
    }

    status = nethernet_random_uuid(message_id, false);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    return signaling_send_text(signaling, signaling->outgoing,
                               nethernet_signaling_message_write(NETHERNET_SIGNALING_MESSAGE_SIGNAL, to, text,
                                                                 text_size, message_id, signaling->outgoing,
                                                                 sizeof(signaling->outgoing)));
}
