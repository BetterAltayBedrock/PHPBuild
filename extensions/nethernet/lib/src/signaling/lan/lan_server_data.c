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
 * @file lan_server_data.c
 * @brief Server data carried by LAN discovery responses (format version 7).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "signaling/lan/lan_server_data.h"

#include <string.h>

#include "core/encoding/bounded_text.h"

typedef struct lan_cursor {
    uint8_t *out;
    size_t capacity;
    size_t size;
} lan_cursor;

static void lan_put(lan_cursor *cursor, const void *bytes, const size_t size)
{
    if (cursor->out != NULL && cursor->size + size <= cursor->capacity) {
        memcpy(cursor->out + cursor->size, bytes, size);
    }

    cursor->size += size;
}

static void lan_put_varuint(lan_cursor *cursor, uint32_t value)
{
    while (value >= 0x80u) {
        uint8_t byte = (uint8_t)(value | 0x80u);
        lan_put(cursor, &byte, 1);
        value >>= 7;
    }

    const uint8_t last = (uint8_t)value;
    lan_put(cursor, &last, 1);
}

static void lan_put_varint(lan_cursor *cursor, const int32_t value)
{
    const uint32_t encoded = (uint32_t)value << 1;
    lan_put_varuint(cursor, value < 0 ? ~encoded : encoded);
}

static void lan_put_text(lan_cursor *cursor, const char *text)
{
    const size_t size = nethernet_bounded_length(text, NETHERNET_TEXT_LIMIT);
    lan_put_varuint(cursor, (uint32_t)size);
    lan_put(cursor, text, size);
}

static void lan_put_flag(lan_cursor *cursor, const bool value)
{
    const uint8_t byte = value ? 1 : 0;
    lan_put(cursor, &byte, 1);
}

nethernet_status nethernet_lan_server_data_write(const nethernet_lan_server_data *data, uint8_t *out,
                                                 const size_t capacity, size_t *out_size)
{
    lan_cursor cursor = {.out = out, .capacity = capacity, .size = 0};
    const uint8_t version = NETHERNET_LAN_SERVER_DATA_VERSION;
    lan_put(&cursor, &version, 1);
    lan_put_text(&cursor, data->name);
    lan_put_varint(&cursor, data->protocol);
    lan_put_text(&cursor, data->version);
    lan_put_text(&cursor, data->level);
    lan_put_varint(&cursor, data->players);
    lan_put_varint(&cursor, data->max_players);
    lan_put_varint(&cursor, data->game_type);
    lan_put_flag(&cursor, data->editor_world);
    lan_put_flag(&cursor, data->hardcore);
    lan_put_flag(&cursor, data->accepts_online_auth);
    lan_put_flag(&cursor, data->accepts_self_signed_auth);
    lan_put_text(&cursor, data->nonce);
    lan_put_varint(&cursor, data->connection_type);
    *out_size = cursor.size;

    return out != NULL && cursor.size <= capacity ? NETHERNET_STATUS_OK : NETHERNET_STATUS_BUFFER_TOO_SMALL;
}

typedef struct lan_input {
    const uint8_t *bytes;
    size_t size;
    size_t offset;
    bool failed;
} lan_input;

static uint8_t lan_take(lan_input *input)
{
    if (input->offset >= input->size) {
        input->failed = true;

        return 0;
    }

    return input->bytes[input->offset++];
}

static uint32_t lan_take_varuint(lan_input *input)
{
    uint32_t value = 0;

    for (unsigned int shift = 0; shift < 35 && !input->failed; shift += 7) {
        const uint8_t byte = lan_take(input);
        value |= (byte & 0x7fu) << shift;

        if ((byte & 0x80u) == 0) {
            return value;
        }
    }

    input->failed = true;

    return 0;
}

static int32_t lan_take_varint(lan_input *input)
{
    const uint32_t encoded = lan_take_varuint(input);
    const uint32_t magnitude = encoded >> 1;

    return (int32_t)((encoded & 1u) != 0 ? ~magnitude : magnitude);
}

static void lan_take_text(lan_input *input, char *out)
{
    const uint32_t size = lan_take_varuint(input);

    if (input->failed || size > NETHERNET_LAN_TEXT_LIMIT || size > input->size - input->offset) {
        input->failed = true;
        out[0] = '\0';

        return;
    }

    memcpy(out, input->bytes + input->offset, size);
    out[size] = '\0';
    input->offset += size;
}

nethernet_status nethernet_lan_server_data_read(const uint8_t *bytes, const size_t size, nethernet_lan_server_data *out)
{
    lan_input input = {.bytes = bytes, .size = size, .offset = 0, .failed = false};
    memset(out, 0, sizeof(*out));

    if (lan_take(&input) != NETHERNET_LAN_SERVER_DATA_VERSION) {
        return NETHERNET_STATUS_MALFORMED;
    }

    lan_take_text(&input, out->name);
    out->protocol = lan_take_varint(&input);
    lan_take_text(&input, out->version);
    lan_take_text(&input, out->level);
    out->players = lan_take_varint(&input);
    out->max_players = lan_take_varint(&input);
    out->game_type = lan_take_varint(&input);
    out->editor_world = lan_take(&input) != 0;
    out->hardcore = lan_take(&input) != 0;
    out->accepts_online_auth = lan_take(&input) != 0;
    out->accepts_self_signed_auth = lan_take(&input) != 0;
    lan_take_text(&input, out->nonce);
    out->connection_type = lan_take_varint(&input);

    return input.failed || input.offset != size ? NETHERNET_STATUS_MALFORMED : NETHERNET_STATUS_OK;
}
