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
 * @file turn_constants.h
 * @brief Methods, attributes, error codes and timings of TURN over UDP (RFC 8656).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_TURN_TURN_CONSTANTS_H
#define NETHERNET_TRANSPORT_TURN_TURN_CONSTANTS_H

#define NETHERNET_TURN_ALLOCATE_REQUEST          0x0003u /**< Allocate request. */
#define NETHERNET_TURN_ALLOCATE_SUCCESS          0x0103u /**< Allocate success response. */
#define NETHERNET_TURN_ALLOCATE_ERROR            0x0113u /**< Allocate error response. */
#define NETHERNET_TURN_REFRESH_REQUEST           0x0004u /**< Refresh request. */
#define NETHERNET_TURN_REFRESH_SUCCESS           0x0104u /**< Refresh success response. */
#define NETHERNET_TURN_REFRESH_ERROR             0x0114u /**< Refresh error response. */
#define NETHERNET_TURN_SEND_INDICATION           0x0016u /**< Send indication. */
#define NETHERNET_TURN_DATA_INDICATION           0x0017u /**< Data indication. */
#define NETHERNET_TURN_CREATE_PERMISSION_REQUEST 0x0008u /**< CreatePermission request. */
#define NETHERNET_TURN_CREATE_PERMISSION_SUCCESS 0x0108u /**< CreatePermission success response. */
#define NETHERNET_TURN_CHANNEL_BIND_REQUEST      0x0009u /**< ChannelBind request. */
#define NETHERNET_TURN_CHANNEL_BIND_SUCCESS      0x0109u /**< ChannelBind success response. */
#define NETHERNET_TURN_CHANNEL_BIND_ERROR        0x0119u /**< ChannelBind error response. */

#define NETHERNET_TURN_ATTRIBUTE_CHANNEL_NUMBER      0x000cu /**< Channel number and two reserved bytes. */
#define NETHERNET_TURN_ATTRIBUTE_LIFETIME            0x000du /**< Allocation lifetime in seconds. */
#define NETHERNET_TURN_ATTRIBUTE_DATA                0x0013u /**< Relayed datagram. */
#define NETHERNET_TURN_ATTRIBUTE_REALM               0x0014u /**< Realm of the long-term credentials. */
#define NETHERNET_TURN_ATTRIBUTE_NONCE               0x0015u /**< Nonce of the long-term credentials. */
#define NETHERNET_TURN_ATTRIBUTE_REQUESTED_TRANSPORT 0x0019u /**< Transport protocol of the allocation. */

#define NETHERNET_TURN_TRANSPORT_UDP 17u /**< Protocol number of UDP in REQUESTED-TRANSPORT. */

#define NETHERNET_TURN_ERROR_FORBIDDEN                403u /**< The peer or the request is not allowed. */
#define NETHERNET_TURN_ERROR_ALLOCATION_MISMATCH      437u /**< No allocation, or already one, for the 5-tuple. */
#define NETHERNET_TURN_ERROR_STALE_NONCE              438u /**< The nonce expired; retry with the new one. */
#define NETHERNET_TURN_ERROR_WRONG_CREDENTIALS        441u /**< The credentials differ from those of the allocation. */
#define NETHERNET_TURN_ERROR_ALLOCATION_QUOTA_REACHED 486u /**< The user holds too many allocations. */
#define NETHERNET_TURN_ERROR_INSUFFICIENT_CAPACITY    508u /**< The server has no relayed address left. */

#define NETHERNET_TURN_CHANNEL_FIRST 0x4000u /**< First channel number. */
#define NETHERNET_TURN_CHANNEL_LAST  0x4fffu /**< Last channel number. */
#define NETHERNET_TURN_CHANNEL_COUNT 4096u   /**< Channel numbers available. */

#define NETHERNET_TURN_DEFAULT_LIFETIME_S    600u /**< Allocation lifetime assumed when the server names none. */
#define NETHERNET_TURN_PERMISSION_LIFETIME_S 300u /**< Lifetime of a permission. */
#define NETHERNET_TURN_CHANNEL_LIFETIME_S    600u /**< Lifetime of a channel binding. */
#define NETHERNET_TURN_CHANNEL_REUSE_S       300u /**< Wait before an expired channel number is bound to another
                                                       peer. */

#endif /* NETHERNET_TRANSPORT_TURN_TURN_CONSTANTS_H */
