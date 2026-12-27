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
 * @file turn_channel_data.c
 * @brief ChannelData messages.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/turn/turn_channel_data.h"

#include <string.h>

#include "transport/turn/turn_constants.h"

bool nethernet_turn_channel_data_is(const uint8_t *data, const size_t size)
{
    return size >= NETHERNET_TURN_CHANNEL_DATA_HEADER_SIZE && (data[0] & 0xc0u) == 0x40u;
}

nethernet_status nethernet_turn_channel_data_write(const uint16_t channel, const void *payload, const size_t size,
                                                   uint8_t *out, const size_t capacity, size_t *out_size)
{
    if (channel < NETHERNET_TURN_CHANNEL_FIRST || channel > NETHERNET_TURN_CHANNEL_LAST || size > 65535u ||
        (payload == NULL && size > 0)) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    *out_size = NETHERNET_TURN_CHANNEL_DATA_HEADER_SIZE + size;

    if (capacity < *out_size) {
        return NETHERNET_STATUS_BUFFER_TOO_SMALL;
    }

    out[0] = (uint8_t)(channel >> 8);
    out[1] = (uint8_t)channel;
    out[2] = (uint8_t)(size >> 8);
    out[3] = (uint8_t)size;

    if (size > 0) {
        memcpy(out + NETHERNET_TURN_CHANNEL_DATA_HEADER_SIZE, payload, size);
    }

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_turn_channel_data_read(const uint8_t *data, const size_t size, uint16_t *out_channel,
                                                  const uint8_t **out_payload, size_t *out_size)
{
    if (!nethernet_turn_channel_data_is(data, size)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const uint16_t channel = (uint16_t)((unsigned int)data[0] << 8 | data[1]);
    const size_t length = (size_t)data[2] << 8 | data[3];

    if (channel > NETHERNET_TURN_CHANNEL_LAST || length > size - NETHERNET_TURN_CHANNEL_DATA_HEADER_SIZE) {
        return NETHERNET_STATUS_MALFORMED;
    }

    *out_channel = channel;
    *out_payload = data + NETHERNET_TURN_CHANNEL_DATA_HEADER_SIZE;
    *out_size = length;

    return NETHERNET_STATUS_OK;
}
