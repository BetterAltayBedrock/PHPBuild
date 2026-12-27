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
 * @file xbox_signaling_message.c
 * @brief JSON messages of the Minecraft signaling service: signals between network IDs, relay credentials and acks.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/xbox/service/xbox_signaling_message.h"

#include <string.h>

#include "core/json/json_reader.h"
#include "core/json/json_writer.h"

#define MESSAGE_KEY_MESSAGE               "Message"
#define MESSAGE_KEY_MESSAGE_ID            "MessageId"
#define MESSAGE_KEY_TO                    "To"
#define MESSAGE_KEY_TYPE                  "Type"
#define MESSAGE_KEY_FROM                  "From"
#define MESSAGE_KEY_EXPIRATION_IN_SECONDS "ExpirationInSeconds"
#define MESSAGE_KEY_TURN_AUTH_SERVERS     "TurnAuthServers"
#define MESSAGE_KEY_USERNAME              "Username"
#define MESSAGE_KEY_PASSWORD              "Password"
#define MESSAGE_KEY_URLS                  "Urls"

enum { message_tokens = 256 };

size_t nethernet_signaling_message_write(const nethernet_signaling_message_type type, const char *to, const char *text,
                                         const size_t text_size, const char *message_id, char *out,
                                         const size_t capacity)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, out, capacity);
    nethernet_json_writer_begin_object(&writer);

    if (type != NETHERNET_SIGNALING_MESSAGE_PING) {
        nethernet_json_writer_key(&writer, MESSAGE_KEY_MESSAGE);
        nethernet_json_writer_string_bytes(&writer, text, text_size);
        nethernet_json_writer_key(&writer, MESSAGE_KEY_MESSAGE_ID);
        nethernet_json_writer_string(&writer, message_id);
        nethernet_json_writer_key(&writer, MESSAGE_KEY_TO);
        nethernet_json_writer_string(&writer, to);
    }

    nethernet_json_writer_key(&writer, MESSAGE_KEY_TYPE);
    nethernet_json_writer_integer(&writer, type);
    nethernet_json_writer_end_object(&writer);
    size_t size = 0;

    return nethernet_json_writer_finish(&writer, &size) == NETHERNET_STATUS_OK ? size : 0;
}

nethernet_status nethernet_signaling_message_read(const char *json, const size_t size, char *buffer,
                                                  const size_t capacity, nethernet_signaling_message *out)
{
    nethernet_json_token tokens[message_tokens];
    nethernet_json_document document;
    size_t length = 0;
    memset(out, 0, sizeof(*out));
    buffer[0] = '\0';
    out->text = buffer;

    if (nethernet_json_parse(json, size, tokens, message_tokens, &document) != NETHERNET_STATUS_OK ||
        !nethernet_json_integer(&document, nethernet_json_member(&document, 0, MESSAGE_KEY_TYPE), &out->type)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t from = nethernet_json_member(&document, 0, MESSAGE_KEY_FROM);
    const size_t text = nethernet_json_member(&document, 0, MESSAGE_KEY_MESSAGE);

    if (from != SIZE_MAX && !nethernet_json_string(&document, from, out->from, sizeof(out->from), &length)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (text != SIZE_MAX && !nethernet_json_string(&document, text, buffer, capacity, &out->text_size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}

static void servers_text(const nethernet_json_document *document, const size_t object, const char *name, char *out)
{
    size_t size = 0;

    if (!nethernet_json_string(document, nethernet_json_member(document, object, name), out,
                               NETHERNET_ICE_SERVER_TEXT_LIMIT, &size)) {
        out[0] = '\0';
    }
}

nethernet_status nethernet_ice_servers_read_value(const nethernet_json_document *document, const size_t object,
                                                  nethernet_ice_servers *out)
{
    memset(out, 0, sizeof(*out));

    if (nethernet_json_type_of(document, object) != NETHERNET_JSON_OBJECT) {
        return NETHERNET_STATUS_MALFORMED;
    }

    (void)nethernet_json_integer(document, nethernet_json_member(document, object, MESSAGE_KEY_EXPIRATION_IN_SECONDS),
                                 &out->expires_in_s);
    const size_t list = nethernet_json_member(document, object, MESSAGE_KEY_TURN_AUTH_SERVERS);

    for (size_t position = 0; out->count < NETHERNET_ICE_SERVER_LIMIT; ++position) {
        const size_t entry = nethernet_json_element(document, list, position);

        if (entry == SIZE_MAX) {
            break;
        }

        nethernet_ice_server *server = &out->servers[out->count];
        servers_text(document, entry, MESSAGE_KEY_USERNAME, server->username);
        servers_text(document, entry, MESSAGE_KEY_PASSWORD, server->password);
        const size_t urls = nethernet_json_member(document, entry, MESSAGE_KEY_URLS);

        for (size_t index = 0; server->url_count < NETHERNET_ICE_SERVER_URL_LIMIT; ++index) {
            const size_t url = nethernet_json_element(document, urls, index);
            size_t length = 0;

            if (url == SIZE_MAX) {
                break;
            }

            if (nethernet_json_string(document, url, server->urls[server->url_count], NETHERNET_ICE_SERVER_TEXT_LIMIT,
                                      &length)) {
                server->url_count++;
            }
        }

        out->count += server->url_count > 0 ? 1 : 0;
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_ice_servers_read(const char *json, const size_t size, nethernet_ice_servers *out)
{
    nethernet_json_token tokens[message_tokens];
    nethernet_json_document document;
    memset(out, 0, sizeof(*out));

    return nethernet_json_parse(json, size, tokens, message_tokens, &document) == NETHERNET_STATUS_OK
               ? nethernet_ice_servers_read_value(&document, 0, out)
               : NETHERNET_STATUS_MALFORMED;
}

static bool ice_servers_has_url(const nethernet_ice_server_url *urls, const size_t count,
                                const nethernet_ice_server_url *url)
{
    for (size_t index = 0; index < count; ++index) {
        if (nethernet_ice_server_url_same(&urls[index], url)) {
            return true;
        }
    }

    return false;
}

static bool ice_servers_has_relay(const nethernet_relay_server *relays, const size_t count,
                                  const nethernet_ice_server_url *url)
{
    for (size_t index = 0; index < count; ++index) {
        if (nethernet_ice_server_url_same(&relays[index].url, url)) {
            return true;
        }
    }

    return false;
}

size_t nethernet_ice_servers_binding_urls(const nethernet_ice_servers *servers, nethernet_ice_server_url *out,
                                          const size_t capacity)
{
    size_t count = 0;

    for (size_t server = 0; server < servers->count; ++server) {
        for (size_t index = 0; index < servers->servers[server].url_count && count < capacity; ++index) {
            nethernet_ice_server_url url;

            /* Binding requests go over UDP only. */
            if (nethernet_ice_server_url_parse(servers->servers[server].urls[index], &url) == NETHERNET_STATUS_OK &&
                url.transport == NETHERNET_ICE_TRANSPORT_UDP && !ice_servers_has_url(out, count, &url)) {
                out[count++] = url;
            }
        }
    }

    return count;
}

size_t nethernet_ice_servers_relays(const nethernet_ice_servers *servers, nethernet_relay_server *out,
                                    const size_t capacity)
{
    size_t count = 0;

    for (size_t server = 0; server < servers->count; ++server) {
        const nethernet_ice_server *entry = &servers->servers[server];

        for (size_t index = 0; index < entry->url_count && count < capacity; ++index) {
            nethernet_relay_server relay;

            if (nethernet_relay_server_parse(entry->urls[index], entry->username, entry->password, &relay) ==
                    NETHERNET_STATUS_OK &&
                !ice_servers_has_relay(out, count, &relay.url)) {
                out[count++] = relay;
            }
        }
    }

    return count;
}
