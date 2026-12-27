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
 * @file ice_path.h
 * @brief Ways a datagram travels between the local socket and a remote candidate: directly or through a TURN relay.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_ICE_PATH_H
#define NETHERNET_TRANSPORT_ICE_ICE_PATH_H

/** @brief Local base of a candidate pair. */
typedef enum nethernet_ice_path {
    NETHERNET_ICE_PATH_DIRECT = 0, /**< From the session socket; host and server-reflexive candidates. */
    NETHERNET_ICE_PATH_RELAY,      /**< Through the TURN allocation of the socket; relayed candidate. */
    NETHERNET_ICE_PATH_COUNT,      /**< Number of paths; not a path. */
} nethernet_ice_path;

#endif /* NETHERNET_TRANSPORT_ICE_ICE_PATH_H */
