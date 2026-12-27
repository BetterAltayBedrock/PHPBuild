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
 * @file xbox_session_publisher.c
 * @brief Xbox Live multiplayer session that lets friends find and join a world, kept alive through real-time activity.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/service/xbox_session_publisher.h"

#include <stdio.h>
#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/json/json_reader.h"
#include "core/json/json_writer.h"
#include "core/log/log_fields.h"
#include "core/memory/allocation.h"
#include "core/timing/monotonic_clock/monotonic_clock.h"
#include "platform/runtime/runtime_access.h"
#include "security/crypto/random_uuid.h"
#include "signaling/xbox/account/xbox_signature.h"
#include "web/http/http_names.h"
#include "web/websocket/websocket_client.h"

#define PUBLISHER_SUBSCRIBE_RESOURCE "https://sessiondirectory.xboxlive.com/connections/"
/* RTA request: operation 1 (subscribe), sequence number and resource. */
#define PUBLISHER_SUBSCRIBE_FORMAT "[1,%u,\"" PUBLISHER_SUBSCRIBE_RESOURCE "\"]"
#define PUBLISHER_TEXT_LIMIT       128u
#define PUBLISHER_BODY_LIMIT       8192u

#define PUBLISHER_VALUE_ADVENTURE                "Adventure"
#define PUBLISHER_VALUE_CREATIVE                 "Creative"
#define PUBLISHER_VALUE_SURVIVAL                 "Survival"
#define PUBLISHER_KEY_BROADCAST_SETTING          "BroadcastSetting"
#define PUBLISHER_KEY_CROSS_PLAY_DISABLED        "CrossPlayDisabled"
#define PUBLISHER_KEY_JOINABILITY                "Joinability"
#define PUBLISHER_VALUE_INVITE_ONLY              "invite_only"
#define PUBLISHER_VALUE_JOINABLE_BY_FRIENDS      "joinable_by_friends"
#define PUBLISHER_KEY_LAN_GAME                   "LanGame"
#define PUBLISHER_KEY_MAX_MEMBER_COUNT           "MaxMemberCount"
#define PUBLISHER_KEY_MEMBER_COUNT               "MemberCount"
#define PUBLISHER_KEY_ONLINE_CROSS_PLATFORM_GAME "OnlineCrossPlatformGame"
#define PUBLISHER_KEY_SUPPORTED_CONNECTIONS      "SupportedConnections"
#define PUBLISHER_KEY_CONNECTION_TYPE            "ConnectionType"
#define PUBLISHER_KEY_HOST_IP_ADDRESS            "HostIpAddress"
#define PUBLISHER_KEY_HOST_PORT                  "HostPort"
#define PUBLISHER_KEY_NETHER_NET_ID              "NetherNetId"
#define PUBLISHER_KEY_MESSAGING_ID               "PmsgId"
#define PUBLISHER_KEY_TITLE_ID                   "TitleId"
#define PUBLISHER_KEY_TRANSPORT_LAYER            "TransportLayer"
#define PUBLISHER_KEY_HOST_NAME                  "hostName"
#define PUBLISHER_KEY_IS_EDITOR_WORLD            "isEditorWorld"
#define PUBLISHER_KEY_IS_HARDCORE                "isHardcore"
#define PUBLISHER_KEY_LEVEL_ID                   "levelId"
#define PUBLISHER_VALUE_LEVEL                    "level"
#define PUBLISHER_KEY_OWNER_ID                   "ownerId"
#define PUBLISHER_KEY_PROTOCOL                   "protocol"
#define PUBLISHER_KEY_RAK_NET_GUID               "rakNetGUID"
#define PUBLISHER_KEY_VERSION                    "version"
#define PUBLISHER_KEY_WORLD_NAME                 "worldName"
#define PUBLISHER_KEY_WORLD_TYPE                 "worldType"
#define PUBLISHER_KEY_MEMBERS                    "members"
#define PUBLISHER_KEY_ME                         "me"
#define PUBLISHER_KEY_CONSTANTS                  "constants"
#define PUBLISHER_KEY_SYSTEM                     "system"
#define PUBLISHER_KEY_INITIALIZE                 "initialize"
#define PUBLISHER_KEY_XUID                       "xuid"
#define PUBLISHER_KEY_PROPERTIES                 "properties"
#define PUBLISHER_KEY_ACTIVE                     "active"
#define PUBLISHER_KEY_CONNECTION                 "connection"
#define PUBLISHER_KEY_SUBSCRIPTION               "subscription"
#define PUBLISHER_KEY_CHANGE_TYPES               "changeTypes"
#define PUBLISHER_VALUE_EVERYTHING               "everything"
#define PUBLISHER_KEY_ID                         "id"
#define PUBLISHER_KEY_CUSTOM                     "custom"
#define PUBLISHER_KEY_JOIN_RESTRICTION           "joinRestriction"
#define PUBLISHER_VALUE_LOCAL                    "local"
#define PUBLISHER_VALUE_FOLLOWED                 "followed"
#define PUBLISHER_KEY_READ_RESTRICTION           "readRestriction"
#define PUBLISHER_KEY_SESSION_REF                "sessionRef"
#define PUBLISHER_KEY_NAME                       "name"
#define PUBLISHER_KEY_SCID                       "scid"
#define PUBLISHER_KEY_TEMPLATE_NAME              "templateName"
#define PUBLISHER_KEY_TYPE                       "type"
#define PUBLISHER_VALUE_ACTIVITY                 "activity"
#define PUBLISHER_KEY_CONNECTION_ID              "ConnectionId"

/* Requests of the session directory. */
#define PUBLISHER_PATH_HANDLES "%s/handles"
#define PUBLISHER_PATH_SESSION "%s/serviceconfigs/%s/sessionTemplates/%s/sessions/%s"

/* Header lines of the requests: authorization, signature, contract and the condition of a creation. */
#define PUBLISHER_RTA_HEADERS NETHERNET_HTTP_AUTHORIZATION_FORMAT NETHERNET_XBOX_SIGNATURE_FORMAT
#define PUBLISHER_REQUEST_HEADERS                                                                                      \
    PUBLISHER_RTA_HEADERS NETHERNET_XBOX_CONTRACT_HEADER "107" NETHERNET_HTTP_LINE_END "%s"
#define PUBLISHER_ONLY_IF_ABSENT "If-None-Match: *" NETHERNET_HTTP_LINE_END

/* Values of the game type of a world; survival is zero. */
#define PUBLISHER_GAME_CREATIVE  1
#define PUBLISHER_GAME_ADVENTURE 2

/* Values of "BroadcastSetting": who sees the world. */
#define PUBLISHER_BROADCAST_INVITE_ONLY        1
#define PUBLISHER_BROADCAST_FRIENDS            2
#define PUBLISHER_BROADCAST_FRIENDS_OF_FRIENDS 3

/* Values of "ConnectionType": signaling through plain WebSocket messages, or through JSON-RPC. */
#define PUBLISHER_CONNECTION_WEBSOCKET 3
#define PUBLISHER_CONNECTION_JSON_RPC  7

/** @brief Request the publisher has in flight. */
typedef enum publisher_step { PUBLISHER_IDLE = 0, PUBLISHER_CREATE, PUBLISHER_HANDLE, PUBLISHER_UPDATE } publisher_step;

/* World being published, with its own copies of the strings. */
typedef struct publisher_world {
    char host_name[PUBLISHER_TEXT_LIMIT];  /* Copy of the host name. */
    char world_name[PUBLISHER_TEXT_LIMIT]; /* Copy of the world name. */
    char version[PUBLISHER_TEXT_LIMIT];    /* Copy of the version. */
    nethernet_xbox_world world;            /* World; its strings point at the copies. */
} publisher_world;

struct nethernet_xbox_session_publisher {
    nethernet_xbox_account *account;
    nethernet_xbox_account_watcher watcher;
    nethernet_websocket_client *rta;
    bool rta_open;
    uint32_t sequence;
    char connection_id[PUBLISHER_TEXT_LIMIT];
    char session_name[NETHERNET_UUID_TEXT_SIZE];
    char subscription_id[NETHERNET_UUID_TEXT_SIZE];
    bool created;
    bool handle_written;
    bool dirty;
    bool closing;
    publisher_step step;
    nethernet_http_fetch *fetch;
    nethernet_timer retry_timer;
    uint32_t retry_ms;
    publisher_world published;
    bool warned;
    char body[PUBLISHER_BODY_LIMIT];
};

static void publisher_advance(nethernet_xbox_session_publisher *publisher);

static void publisher_copy_world(nethernet_xbox_session_publisher *publisher, const nethernet_xbox_world *world)
{
    publisher->published.world = *world;
    (void)snprintf(publisher->published.host_name, sizeof(publisher->published.host_name), "%s",
                   world->host_name != NULL ? world->host_name : "");
    (void)snprintf(publisher->published.world_name, sizeof(publisher->published.world_name), "%s",
                   world->world_name != NULL ? world->world_name : "");
    (void)snprintf(publisher->published.version, sizeof(publisher->published.version), "%s",
                   world->version != NULL ? world->version : "");
    publisher->published.world.host_name = publisher->published.host_name;
    publisher->published.world.world_name = publisher->published.world_name;
    publisher->published.world.version = publisher->published.version;
}

static const char *publisher_game_type(const int32_t game_type)
{
    if (game_type == PUBLISHER_GAME_CREATIVE) {
        return PUBLISHER_VALUE_CREATIVE;
    }

    return game_type == PUBLISHER_GAME_ADVENTURE ? PUBLISHER_VALUE_ADVENTURE : PUBLISHER_VALUE_SURVIVAL;
}

static void publisher_write_custom(nethernet_json_writer *writer, const nethernet_xbox_session_publisher *publisher)
{
    const nethernet_xbox_world *world = &publisher->published.world;
    const bool json_rpc = world->signaling == NETHERNET_XBOX_SIGNALING_JSON_RPC;
    int broadcast = PUBLISHER_BROADCAST_FRIENDS_OF_FRIENDS;

    if (world->joinability == NETHERNET_XBOX_INVITE_ONLY) {
        broadcast = PUBLISHER_BROADCAST_INVITE_ONLY;
    } else if (world->joinability == NETHERNET_XBOX_JOINABLE_BY_FRIENDS) {
        broadcast = PUBLISHER_BROADCAST_FRIENDS;
    }

    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_BROADCAST_SETTING);
    nethernet_json_writer_integer(writer, broadcast);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_CROSS_PLAY_DISABLED);
    nethernet_json_writer_boolean(writer, false);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_JOINABILITY);
    nethernet_json_writer_string(writer, world->joinability == NETHERNET_XBOX_INVITE_ONLY
                                         ? PUBLISHER_VALUE_INVITE_ONLY
                                         : PUBLISHER_VALUE_JOINABLE_BY_FRIENDS);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_LAN_GAME);
    nethernet_json_writer_boolean(writer, false);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_MAX_MEMBER_COUNT);
    nethernet_json_writer_integer(writer, world->max_players);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_MEMBER_COUNT);
    nethernet_json_writer_integer(writer, world->players);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_ONLINE_CROSS_PLATFORM_GAME);
    nethernet_json_writer_boolean(writer, true);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_SUPPORTED_CONNECTIONS);
    nethernet_json_writer_begin_array(writer);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_CONNECTION_TYPE);
    nethernet_json_writer_integer(writer, json_rpc ? PUBLISHER_CONNECTION_JSON_RPC : PUBLISHER_CONNECTION_WEBSOCKET);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_HOST_IP_ADDRESS);
    nethernet_json_writer_string(writer, "");
    nethernet_json_writer_key(writer, PUBLISHER_KEY_HOST_PORT);
    nethernet_json_writer_integer(writer, 0);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_NETHER_NET_ID);
    nethernet_json_writer_unsigned(writer, world->network_id);

    if (json_rpc) {
        nethernet_json_writer_key(writer, PUBLISHER_KEY_MESSAGING_ID);
        nethernet_json_writer_string(writer, publisher->account->minecraft.messaging_id);
    }

    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_end_array(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_TITLE_ID);
    nethernet_json_writer_integer(writer, 0);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_TRANSPORT_LAYER);
    nethernet_json_writer_integer(writer, 2);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_HOST_NAME);
    nethernet_json_writer_string(writer, world->host_name);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_IS_EDITOR_WORLD);
    nethernet_json_writer_boolean(writer, false);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_IS_HARDCORE);
    nethernet_json_writer_boolean(writer, false);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_LEVEL_ID);
    nethernet_json_writer_string(writer, PUBLISHER_VALUE_LEVEL);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_OWNER_ID);
    nethernet_json_writer_string(writer, publisher->account->sisu.authorization.xuid);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_PROTOCOL);
    nethernet_json_writer_integer(writer, world->protocol);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_RAK_NET_GUID);
    nethernet_json_writer_string(writer, "");
    nethernet_json_writer_key(writer, PUBLISHER_KEY_VERSION);
    nethernet_json_writer_string(writer, world->version);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_WORLD_NAME);
    nethernet_json_writer_string(writer, world->world_name);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_WORLD_TYPE);
    nethernet_json_writer_string(writer, publisher_game_type(world->game_type));
    nethernet_json_writer_end_object(writer);
}

static void publisher_write_member(nethernet_json_writer *writer, const nethernet_xbox_session_publisher *publisher)
{
    nethernet_json_writer_key(writer, PUBLISHER_KEY_MEMBERS);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_ME);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_CONSTANTS);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_SYSTEM);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_INITIALIZE);
    nethernet_json_writer_boolean(writer, true);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_XUID);
    nethernet_json_writer_string(writer, publisher->account->sisu.authorization.xuid);
    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_PROPERTIES);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_SYSTEM);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_ACTIVE);
    nethernet_json_writer_boolean(writer, true);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_CONNECTION);
    nethernet_json_writer_string(writer, publisher->connection_id);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_SUBSCRIPTION);
    nethernet_json_writer_begin_object(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_CHANGE_TYPES);
    nethernet_json_writer_begin_array(writer);
    nethernet_json_writer_string(writer, PUBLISHER_VALUE_EVERYTHING);
    nethernet_json_writer_end_array(writer);
    nethernet_json_writer_key(writer, PUBLISHER_KEY_ID);
    nethernet_json_writer_string(writer, publisher->subscription_id);
    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_end_object(writer);
    nethernet_json_writer_end_object(writer);
}

/* Every write carries the world properties and the member with its current real-time activity connection. */
static size_t publisher_session_body(nethernet_xbox_session_publisher *publisher)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, publisher->body, sizeof(publisher->body));
    nethernet_json_writer_begin_object(&writer);

    nethernet_json_writer_key(&writer, PUBLISHER_KEY_PROPERTIES);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_CUSTOM);
    publisher_write_custom(&writer, publisher);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_SYSTEM);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_JOIN_RESTRICTION);
    nethernet_json_writer_string(&writer, publisher->published.world.joinability == NETHERNET_XBOX_INVITE_ONLY
                                          ? PUBLISHER_VALUE_LOCAL
                                          : PUBLISHER_VALUE_FOLLOWED);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_READ_RESTRICTION);
    nethernet_json_writer_string(&writer, PUBLISHER_VALUE_FOLLOWED);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_end_object(&writer);

    publisher_write_member(&writer, publisher);
    nethernet_json_writer_end_object(&writer);
    size_t size = 0;

    return nethernet_json_writer_finish(&writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

static size_t publisher_handle_body(nethernet_xbox_session_publisher *publisher)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, publisher->body, sizeof(publisher->body));
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_SESSION_REF);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_NAME);
    nethernet_json_writer_string(&writer, publisher->session_name);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_SCID);
    nethernet_json_writer_string(&writer, NETHERNET_XBOX_SERVICE_CONFIG_ID);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_TEMPLATE_NAME);
    nethernet_json_writer_string(&writer, NETHERNET_XBOX_SESSION_TEMPLATE);
    nethernet_json_writer_end_object(&writer);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_TYPE);
    nethernet_json_writer_string(&writer, PUBLISHER_VALUE_ACTIVITY);
    nethernet_json_writer_key(&writer, PUBLISHER_KEY_VERSION);
    nethernet_json_writer_integer(&writer, 1);
    nethernet_json_writer_end_object(&writer);
    size_t size = 0;

    return nethernet_json_writer_finish(&writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

static void publisher_retry(nethernet_xbox_session_publisher *publisher)
{
    nethernet_timer_wheel *timers = nethernet_worker_timers(publisher->account->worker);
    nethernet_timer_wheel_cancel(timers, &publisher->retry_timer);
    nethernet_timer_wheel_arm(timers, &publisher->retry_timer,
                              nethernet_monotonic_clock_now_ms() + publisher->retry_ms);
    publisher->retry_ms =
        publisher->retry_ms >= NETHERNET_XBOX_RETRY_MAX_MS / 2 ? NETHERNET_XBOX_RETRY_MAX_MS : publisher->retry_ms * 2;
}

static void publisher_free(nethernet_xbox_session_publisher *publisher)
{
    nethernet_xbox_account *account = publisher->account;
    nethernet_timer_wheel_cancel(nethernet_worker_timers(account->worker), &publisher->retry_timer);
    nethernet_websocket_client_close(publisher->rta);
    nethernet_release(account->allocator, publisher, sizeof(*publisher));
    nethernet_xbox_account_release(account);
}

static void publisher_on_response(void *context, const nethernet_status status, const nethernet_http_message *response)
{
    nethernet_xbox_session_publisher *publisher = context;
    const publisher_step step = publisher->step;
    publisher->fetch = NULL;
    publisher->step = PUBLISHER_IDLE;
    const bool success = status == NETHERNET_STATUS_OK && nethernet_http_status_is_success(response->status);

    if (!success) {
        NETHERNET_LOG_FIELDS(nethernet_runtime_log_category(publisher->account->runtime, NETHERNET_LOG_XBOX),
                             NETHERNET_LOG_LEVEL_WARNING, "session directory request failed",
                             NETHERNET_LOG_STRING(NETHERNET_FIELD_STATUS, nethernet_status_name(status)),
                             NETHERNET_LOG_UNSIGNED(NETHERNET_FIELD_HTTP, response != NULL ? response->status : 0U));
        publisher_retry(publisher);

        return;
    }

    publisher->retry_ms = NETHERNET_XBOX_RETRY_MIN_MS;
    publisher->created = publisher->created || step == PUBLISHER_CREATE;
    publisher->handle_written = publisher->handle_written || step == PUBLISHER_HANDLE;
    publisher_advance(publisher);
}

static bool publisher_send(nethernet_xbox_session_publisher *publisher, const publisher_step step)
{
    nethernet_xbox_account *account = publisher->account;
    char url[NETHERNET_XBOX_URL_LIMIT + 256];
    char headers[NETHERNET_XBOX_SECRET_LIMIT + NETHERNET_XBOX_SIGNATURE_TEXT_SIZE + 256];
    char signature[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE];
    const char *method = step == PUBLISHER_HANDLE ? NETHERNET_HTTP_METHOD_POST : NETHERNET_HTTP_METHOD_PUT;
    publisher->step = step;
    const size_t size = step == PUBLISHER_HANDLE ? publisher_handle_body(publisher) : publisher_session_body(publisher);

    const int url_size =
        step == PUBLISHER_HANDLE
            ? snprintf(url, sizeof(url), PUBLISHER_PATH_HANDLES, account->addresses.session_directory)
            : snprintf(url, sizeof(url), PUBLISHER_PATH_SESSION, account->addresses.session_directory,
                       NETHERNET_XBOX_SERVICE_CONFIG_ID, NETHERNET_XBOX_SESSION_TEMPLATE, publisher->session_name);

    if (size == 0 || !nethernet_format_fits(url_size, sizeof(url)) ||
        nethernet_xbox_account_sign(account, method, url, account->xbox_authorization, publisher->body, size,
                                    signature) != NETHERNET_STATUS_OK) {
        return false;
    }

    const int headers_size =
        snprintf(headers, sizeof(headers), PUBLISHER_REQUEST_HEADERS, account->xbox_authorization, signature,
                 step == PUBLISHER_CREATE ? PUBLISHER_ONLY_IF_ABSENT : "");

    if (!nethernet_format_fits(headers_size, sizeof(headers))) {
        return false;
    }

    const nethernet_http_fetch_setup setup = {
        .url = url,
        .method = method,
        .content_type = NETHERNET_HTTP_MEDIA_JSON,
        .body = publisher->body,
        .body_size = size,
        .headers = headers,
        .tls = account->tls,
        .response_limit = NETHERNET_XBOX_RESPONSE_LIMIT,
        .timeout_ms = account->request_timeout_ms,
    };

    return nethernet_http_fetch_start(nethernet_runtime_name_resolver(account->runtime), account->worker,
                                      account->allocator, &setup, publisher_on_response, publisher,
                                      &publisher->fetch) == NETHERNET_STATUS_OK;
}

/* Runs the next request: create the session, write the handle, then publish changes as they come. */
static void publisher_advance(nethernet_xbox_session_publisher *publisher)
{
    if (publisher->closing || publisher->fetch != NULL || publisher->connection_id[0] == '\0' ||
        !nethernet_xbox_account_is_ready(publisher->account)) {
        return;
    }

    publisher_step next = PUBLISHER_IDLE;

    if (publisher->published.world.signaling == NETHERNET_XBOX_SIGNALING_JSON_RPC &&
        publisher->account->minecraft.messaging_id[0] == '\0' && !publisher->warned) {
        publisher->warned = true;
        NETHERNET_LOG_MESSAGE(nethernet_runtime_log_category(publisher->account->runtime, NETHERNET_LOG_XBOX),
                              NETHERNET_LOG_LEVEL_WARNING,
                              "the service token names no messaging ID; the session cannot be joined through JSON-RPC");
    }

    if (!publisher->created) {
        next = PUBLISHER_CREATE;
    } else if (!publisher->handle_written) {
        next = PUBLISHER_HANDLE;
    } else if (publisher->dirty) {
        next = PUBLISHER_UPDATE;
    }

    if (next == PUBLISHER_IDLE) {
        return;
    }

    if (next == PUBLISHER_UPDATE) {
        publisher->dirty = false;
    }

    if (!publisher_send(publisher, next)) {
        publisher->step = PUBLISHER_IDLE;
        publisher_retry(publisher);
    }
}

static void publisher_rta_subscribe(nethernet_xbox_session_publisher *publisher)
{
    char message[256];
    const int size = snprintf(message, sizeof(message), PUBLISHER_SUBSCRIBE_FORMAT, ++publisher->sequence);
    (void)nethernet_websocket_client_send(publisher->rta, NETHERNET_WEBSOCKET_TEXT, message, (size_t)size);
}

static void publisher_on_rta_open(void *context)
{
    nethernet_xbox_session_publisher *publisher = context;
    publisher->rta_open = true;
    publisher_rta_subscribe(publisher);
}

/* A subscribe answer is [1, sequence, status, subscription, {"ConnectionId": ...}]. */
static void publisher_on_rta_message(void *context, const nethernet_websocket_opcode opcode, const uint8_t *data,
                                     const size_t size)
{
    (void)opcode;
    nethernet_xbox_session_publisher *publisher = context;
    nethernet_json_token tokens[64];
    nethernet_json_document document;
    int64_t type = 0;
    int64_t status = -1;
    size_t length = 0;
    char connection[PUBLISHER_TEXT_LIMIT];

    if (nethernet_json_parse((const char *)data, size, tokens, 64, &document) != NETHERNET_STATUS_OK ||
        !nethernet_json_integer(&document, nethernet_json_element(&document, 0, 0), &type) || type != 1 ||
        !nethernet_json_integer(&document, nethernet_json_element(&document, 0, 2), &status) || status != 0 ||
        !nethernet_json_string(&document,
                               nethernet_json_member(&document, nethernet_json_element(&document, 0, 4),
                                                     PUBLISHER_KEY_CONNECTION_ID), connection, sizeof(connection),
                               &length)) {
        return;
    }

    const bool changed = strcmp(connection, publisher->connection_id) != 0;
    memcpy(publisher->connection_id, connection, length + 1);
    publisher->dirty = publisher->dirty || (changed && publisher->created);
    publisher_advance(publisher);
}

static void publisher_connect_rta(nethernet_xbox_session_publisher *publisher);

static void publisher_on_rta_closed(void *context, const nethernet_status reason, const uint16_t close_code)
{
    (void)reason;
    (void)close_code;
    nethernet_xbox_session_publisher *publisher = context;
    publisher->rta = NULL;
    publisher->rta_open = false;
    publisher_retry(publisher);
}

static const nethernet_websocket_client_events publisher_rta_events = {
    .on_open = publisher_on_rta_open,
    .on_message = publisher_on_rta_message,
    .on_closed = publisher_on_rta_closed,
};

static void publisher_connect_rta(nethernet_xbox_session_publisher *publisher)
{
    nethernet_xbox_account *account = publisher->account;
    char headers[NETHERNET_XBOX_SECRET_LIMIT + NETHERNET_XBOX_SIGNATURE_TEXT_SIZE + 128];
    char signature[NETHERNET_XBOX_SIGNATURE_TEXT_SIZE];

    if (publisher->rta != NULL || publisher->closing || !nethernet_xbox_account_is_ready(account)) {
        return;
    }

    if (nethernet_xbox_account_sign(account, NETHERNET_HTTP_METHOD_GET, account->addresses.real_time_activity,
                                    account->xbox_authorization, NULL, 0, signature) != NETHERNET_STATUS_OK ||
        !nethernet_format_fits(snprintf(headers, sizeof(headers), PUBLISHER_RTA_HEADERS, account->xbox_authorization,
                                        signature), sizeof(headers))) {
        publisher_retry(publisher);

        return;
    }

    const nethernet_websocket_client_setup setup = {
        .url = account->addresses.real_time_activity,
        .subprotocol = NETHERNET_XBOX_RTA_SUBPROTOCOL,
        .headers = headers,
        .tls = account->tls,
        .message_limit = 1u << 20,
        .connect_timeout_ms = account->request_timeout_ms,
    };

    if (nethernet_websocket_client_connect(nethernet_runtime_name_resolver(account->runtime), account->worker,
                                           account->allocator, &setup, &publisher_rta_events, publisher,
                                           &publisher->rta) != NETHERNET_STATUS_OK) {
        publisher_retry(publisher);
    }
}

static void publisher_timer(nethernet_timer *timer, void *context)
{
    (void)timer;
    nethernet_xbox_session_publisher *publisher = context;
    publisher_connect_rta(publisher);
    publisher_advance(publisher);
}

static void publisher_on_tokens(void *context)
{
    nethernet_xbox_session_publisher *publisher = context;
    publisher_connect_rta(publisher);
    publisher_advance(publisher);
}

nethernet_status nethernet_xbox_session_publisher_open(nethernet_xbox_account *account,
                                                       const nethernet_xbox_world *world,
                                                       nethernet_xbox_session_publisher **out_publisher)
{
    *out_publisher = NULL;

    if (account == NULL || world == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    nethernet_xbox_session_publisher *publisher =
        nethernet_allocate_zeroed(account->allocator, sizeof(*publisher), _Alignof(nethernet_xbox_session_publisher));

    if (publisher == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    publisher->account = account;
    publisher->retry_ms = NETHERNET_XBOX_RETRY_MIN_MS;
    publisher_copy_world(publisher, world);

    if (nethernet_random_uuid(publisher->session_name, true) != NETHERNET_STATUS_OK ||
        nethernet_random_uuid(publisher->subscription_id, true) != NETHERNET_STATUS_OK) {
        nethernet_release(account->allocator, publisher, sizeof(*publisher));

        return NETHERNET_STATUS_CRYPTO_FAILURE;
    }

    nethernet_timer_init(&publisher->retry_timer, publisher_timer, publisher);
    publisher->watcher =
        (nethernet_xbox_account_watcher){.next = NULL, .on_tokens = publisher_on_tokens, .context = publisher};
    nethernet_xbox_account_retain(account);
    nethernet_xbox_account_watch(account, &publisher->watcher);
    publisher_connect_rta(publisher);
    *out_publisher = publisher;

    return NETHERNET_STATUS_OK;
}

void nethernet_xbox_session_publisher_update(nethernet_xbox_session_publisher *publisher,
                                             const nethernet_xbox_world *world)
{
    publisher_copy_world(publisher, world);
    publisher->dirty = publisher->created;
    publisher_advance(publisher);
}

void nethernet_xbox_session_publisher_close(nethernet_xbox_session_publisher *publisher)
{
    if (publisher == NULL) {
        return;
    }

    publisher->closing = true;
    nethernet_xbox_account_unwatch(publisher->account, &publisher->watcher);

    if (publisher->fetch != NULL) {
        nethernet_http_fetch_cancel(publisher->fetch);
        publisher->fetch = NULL;
    }

    publisher_free(publisher);
}
