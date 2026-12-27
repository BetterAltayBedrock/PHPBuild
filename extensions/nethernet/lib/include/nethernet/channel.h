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
 * @file channel.h
 * @brief The two NetherNet data channels of a session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_CHANNEL_H
#define NETHERNET_CHANNEL_H

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

/** @brief Data channel of a NetherNet session. */
typedef enum nethernet_channel {
    NETHERNET_CHANNEL_RELIABLE = 0,   /**< "ReliableDataChannel": ordered, retransmitted, split into segments. */
    NETHERNET_CHANNEL_UNRELIABLE = 1, /**< "UnreliableDataChannel": unordered, never retransmitted, never split. */
} nethernet_channel;

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_CHANNEL_H */
