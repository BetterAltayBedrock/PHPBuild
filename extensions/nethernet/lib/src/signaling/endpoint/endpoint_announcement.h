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
 * @file endpoint_announcement.h
 * @brief Owned copy of the server announcement of endpoint signaling and its JSON form.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_ANNOUNCEMENT_H
#define NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_ANNOUNCEMENT_H

#include <stddef.h>

#include "nethernet/listener.h"
#include "nethernet/status.h"

#define NETHERNET_ANNOUNCEMENT_TEXT_LIMIT 128u /**< Longest text field kept. */

/** @brief Announcement with its texts stored inline. */
typedef struct nethernet_endpoint_announcement {
    char name[NETHERNET_ANNOUNCEMENT_TEXT_LIMIT + 1];    /**< Server name. */
    char version[NETHERNET_ANNOUNCEMENT_TEXT_LIMIT + 1]; /**< Game version. */
    char level[NETHERNET_ANNOUNCEMENT_TEXT_LIMIT + 1];   /**< World name. */
    int32_t protocol;                                    /**< Protocol version. */
    int32_t players;                                     /**< Players online. */
    int32_t max_players;                                 /**< Player limit. */
    int32_t game_type;                                   /**< Game type. */
} nethernet_endpoint_announcement;

/** @brief Copies a public announcement; texts longer than the limit are cut, null texts become empty. */
void nethernet_endpoint_announcement_copy(nethernet_endpoint_announcement *out,
                                          const nethernet_announcement *announcement);

/** @brief Returns a public view whose texts point into @p announcement. */
nethernet_announcement nethernet_endpoint_announcement_view(const nethernet_endpoint_announcement *announcement);

/**
 * @brief Writes the JSON body of GET /v1/join.
 *
 * @param announcement Announcement.
 * @param buffer       Destination.
 * @param capacity     Destination size.
 * @param out_size     Receives the length without terminator.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_BUFFER_TOO_SMALL.
 */
nethernet_status nethernet_endpoint_announcement_write(const nethernet_endpoint_announcement *announcement,
                                                       char *buffer, size_t capacity, size_t *out_size);

/**
 * @brief Reads the JSON body of GET /v1/join; missing members stay empty or zero.
 *
 * @param text Body.
 * @param size Body size.
 * @param out  Receives the announcement.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_endpoint_announcement_read(const char *text, size_t size,
                                                      nethernet_endpoint_announcement *out);

#endif /* NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_ANNOUNCEMENT_H */
