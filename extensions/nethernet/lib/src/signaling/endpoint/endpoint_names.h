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
 * @file endpoint_names.h
 * @brief Names of endpoint signaling, equal on the listener and on the dialing side.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_NAMES_H
#define NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_NAMES_H

/** @brief Port a listener serves the endpoint on unless told otherwise. */
#define NETHERNET_ENDPOINT_DEFAULT_PORT 7551u

/** @brief Path of the announcement; a join adds "/" and the network ID of the player. */
#define NETHERNET_ENDPOINT_PATH_JOIN "/v1/join"

/** @brief Media type of offers and answers. */
#define NETHERNET_ENDPOINT_MEDIA_SDP "application/sdp"

#endif /* NETHERNET_SIGNALING_ENDPOINT_ENDPOINT_NAMES_H */
