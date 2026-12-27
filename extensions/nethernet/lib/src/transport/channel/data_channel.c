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
 * @file data_channel.c
 * @brief One WebRTC data channel.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/channel/data_channel.h"

#include <string.h>

#include "core/encoding/bounded_text.h"

const uint8_t *nethernet_data_channel_label(const nethernet_data_channel *channel)
{
    return channel->label;
}

bool nethernet_data_channel_label_equals(const nethernet_data_channel *channel, const char *label)
{
    const size_t size = nethernet_bounded_length(label, NETHERNET_TEXT_LIMIT);

    return size == channel->label_size && memcmp(channel->label, label, size) == 0;
}
