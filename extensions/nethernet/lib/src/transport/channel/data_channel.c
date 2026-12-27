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
 * @file data_channel.c
 * @brief One WebRTC data channel.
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
