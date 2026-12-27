/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file endpoint_announcement.c
 * @brief Server announcement of endpoint signaling.
 */

#include "signaling/endpoint/endpoint_announcement.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/json/json_reader.h"
#include "core/json/json_writer.h"

#define ANNOUNCEMENT_KEY_DATA_VERSION     "dataVersion"
#define ANNOUNCEMENT_KEY_NAME             "name"
#define ANNOUNCEMENT_KEY_PROTOCOL         "protocol"
#define ANNOUNCEMENT_KEY_VERSION          "version"
#define ANNOUNCEMENT_KEY_LEVEL            "level"
#define ANNOUNCEMENT_KEY_PLAYERS          "players"
#define ANNOUNCEMENT_KEY_MAX_PLAYERS      "maxPlayers"
#define ANNOUNCEMENT_KEY_GAME_TYPE        "gameType"
#define ANNOUNCEMENT_KEY_EDITOR           "editor"
#define ANNOUNCEMENT_KEY_HARDCORE         "hardcore"
#define ANNOUNCEMENT_KEY_ONLINE_AUTH      "onlineAuth"
#define ANNOUNCEMENT_KEY_SELF_SIGNED_AUTH "selfSignedAuth"
#define ANNOUNCEMENT_KEY_NONCE            "nonce"
#define ANNOUNCEMENT_KEY_TRANSPORT_LAYER  "transportLayer"
#define ANNOUNCEMENT_KEY_CONNECTION       "connection"

/* What the game expects next to the description of a host reached over NetherNet. */
#define ANNOUNCEMENT_VALUE_DATA_VERSION    7
#define ANNOUNCEMENT_VALUE_TRANSPORT_LAYER 2
#define ANNOUNCEMENT_VALUE_CONNECTION      4

static void announcement_copy_text(char *out, const char *text)
{
    size_t size = text != NULL ? nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT) : 0;
    size = size > NETHERNET_ANNOUNCEMENT_TEXT_LIMIT ? NETHERNET_ANNOUNCEMENT_TEXT_LIMIT : size;

    if (size > 0) {
        memcpy(out, text, size);
    }

    out[size] = '\0';
}

void nethernet_endpoint_announcement_copy(nethernet_endpoint_announcement *out,
                                          const nethernet_announcement *announcement)
{
    announcement_copy_text(out->name, announcement->name);
    announcement_copy_text(out->version, announcement->version);
    announcement_copy_text(out->level, announcement->level);
    out->protocol = announcement->protocol;
    out->players = announcement->players;
    out->max_players = announcement->max_players;
    out->game_type = announcement->game_type;
}

nethernet_announcement nethernet_endpoint_announcement_view(const nethernet_endpoint_announcement *announcement)
{
    return (nethernet_announcement){
        .name = announcement->name,
        .protocol = announcement->protocol,
        .version = announcement->version,
        .level = announcement->level,
        .players = announcement->players,
        .max_players = announcement->max_players,
        .game_type = announcement->game_type,
    };
}

nethernet_status nethernet_endpoint_announcement_write(const nethernet_endpoint_announcement *announcement,
                                                       const bool accepts_self_signed_auth, char *buffer,
                                                       const size_t capacity, size_t *out_size)
{
    nethernet_json_writer writer;
    nethernet_json_writer_init(&writer, buffer, capacity);
    nethernet_json_writer_begin_object(&writer);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_DATA_VERSION);
    nethernet_json_writer_integer(&writer, ANNOUNCEMENT_VALUE_DATA_VERSION);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_NAME);
    nethernet_json_writer_string(&writer, announcement->name);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_PROTOCOL);
    nethernet_json_writer_integer(&writer, announcement->protocol);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_VERSION);
    nethernet_json_writer_string(&writer, announcement->version);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_LEVEL);
    nethernet_json_writer_string(&writer, announcement->level);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_PLAYERS);
    nethernet_json_writer_integer(&writer, announcement->players);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_MAX_PLAYERS);
    nethernet_json_writer_integer(&writer, announcement->max_players);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_GAME_TYPE);
    nethernet_json_writer_integer(&writer, announcement->game_type);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_EDITOR);
    nethernet_json_writer_boolean(&writer, false);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_HARDCORE);
    nethernet_json_writer_boolean(&writer, false);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_ONLINE_AUTH);
    nethernet_json_writer_boolean(&writer, true);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_SELF_SIGNED_AUTH);
    nethernet_json_writer_boolean(&writer, accepts_self_signed_auth);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_NONCE);
    nethernet_json_writer_string(&writer, "");
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_TRANSPORT_LAYER);
    nethernet_json_writer_integer(&writer, ANNOUNCEMENT_VALUE_TRANSPORT_LAYER);
    nethernet_json_writer_key(&writer, ANNOUNCEMENT_KEY_CONNECTION);
    nethernet_json_writer_integer(&writer, ANNOUNCEMENT_VALUE_CONNECTION);
    nethernet_json_writer_end_object(&writer);

    return nethernet_json_writer_finish(&writer, out_size);
}

static void announcement_read_text(const nethernet_json_document *document, const char *key, char *out)
{
    char buffer[4 * NETHERNET_ANNOUNCEMENT_TEXT_LIMIT];
    size_t size = 0;

    if (nethernet_json_string(document, nethernet_json_member(document, 0, key), buffer, sizeof(buffer), &size)) {
        announcement_copy_text(out, buffer);
    }
}

static int32_t announcement_read_number(const nethernet_json_document *document, const char *key)
{
    int64_t value = 0;

    if (!nethernet_json_integer(document, nethernet_json_member(document, 0, key), &value) || value < INT32_MIN ||
        value > INT32_MAX) {
        return 0;
    }

    return (int32_t)value;
}

nethernet_status nethernet_endpoint_announcement_read(const char *text, const size_t size,
                                                      nethernet_endpoint_announcement *out)
{
    nethernet_json_token tokens[64];
    nethernet_json_document document;
    memset(out, 0, sizeof(*out));

    if (nethernet_json_parse(text, size, tokens, 64, &document) != NETHERNET_STATUS_OK ||
        nethernet_json_type_of(&document, 0) != NETHERNET_JSON_OBJECT) {
        return NETHERNET_STATUS_MALFORMED;
    }

    announcement_read_text(&document, ANNOUNCEMENT_KEY_NAME, out->name);
    announcement_read_text(&document, ANNOUNCEMENT_KEY_VERSION, out->version);
    announcement_read_text(&document, ANNOUNCEMENT_KEY_LEVEL, out->level);
    out->protocol = announcement_read_number(&document, ANNOUNCEMENT_KEY_PROTOCOL);
    out->players = announcement_read_number(&document, ANNOUNCEMENT_KEY_PLAYERS);
    out->max_players = announcement_read_number(&document, ANNOUNCEMENT_KEY_MAX_PLAYERS);
    out->game_type = announcement_read_number(&document, ANNOUNCEMENT_KEY_GAME_TYPE);

    return NETHERNET_STATUS_OK;
}
