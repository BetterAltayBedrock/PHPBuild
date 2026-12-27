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
 * @file segment_count.c
 * @brief Number of data channel segments of a NetherNet message.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/connection/segment_count.h"

uint32_t nethernet_segment_count(const size_t message_size, const size_t payload_size)
{
    if (payload_size == 0) {
        return 0;
    }

    if (message_size == 0) {
        return 1;
    }

    const size_t count = (message_size / payload_size) + (message_size % payload_size != 0 ? 1u : 0u);

    return count <= NETHERNET_SEGMENT_COUNT_LIMIT ? (uint32_t)count : 0;
}
