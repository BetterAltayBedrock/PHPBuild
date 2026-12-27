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
 * @file stun_constants.h
 * @brief STUN message types, attribute codes and fixed sizes (RFC 8489, RFC 8445, RFC 8656).
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_TRANSPORT_ICE_STUN_CONSTANTS_H
#define NETHERNET_TRANSPORT_ICE_STUN_CONSTANTS_H

#define NETHERNET_STUN_HEADER_SIZE         20u         /**< Fixed header size. */
#define NETHERNET_STUN_MAGIC_COOKIE        0x2112a442u /**< Value of header bytes 4 to 7. */
#define NETHERNET_STUN_TRANSACTION_ID_SIZE 12u         /**< Size of the transaction identifier. */
#define NETHERNET_STUN_FINGERPRINT_XOR     0x5354554eu /**< Value combined with the FINGERPRINT checksum. */
#define NETHERNET_STUN_MESSAGE_LIMIT       2048u       /**< Largest message processed. */

/** @brief The cookie byte by byte, the start of the mask of an obfuscated address. */
#define NETHERNET_STUN_MAGIC_COOKIE_BYTES 0x21, 0x12, 0xa4, 0x42

/** @brief Class of a message type, whatever its method. */
#define NETHERNET_STUN_CLASS_MASK    0x0110u /**< Bits of the class. */
#define NETHERNET_STUN_CLASS_SUCCESS 0x0100u /**< Success response. */
#define NETHERNET_STUN_CLASS_ERROR   0x0110u /**< Error response. */

#define NETHERNET_STUN_BINDING_REQUEST 0x0001u /**< Binding request. */
#define NETHERNET_STUN_BINDING_SUCCESS 0x0101u /**< Binding success response. */
#define NETHERNET_STUN_BINDING_ERROR   0x0111u /**< Binding error response. */

#define NETHERNET_STUN_ATTRIBUTE_USERNAME            0x0006u /**< "remote-ufrag:local-ufrag". */
#define NETHERNET_STUN_ATTRIBUTE_MESSAGE_INTEGRITY   0x0008u /**< HMAC-SHA1 over the preceding message. */
#define NETHERNET_STUN_ATTRIBUTE_ERROR_CODE          0x0009u /**< Error class, number and reason. */
#define NETHERNET_STUN_ATTRIBUTE_XOR_PEER_ADDRESS    0x0012u /**< TURN peer address. */
#define NETHERNET_STUN_ATTRIBUTE_XOR_RELAYED_ADDRESS 0x0016u /**< TURN relayed address. */
#define NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS  0x0020u /**< Reflexive address, obfuscated form. */
#define NETHERNET_STUN_ATTRIBUTE_PRIORITY            0x0024u /**< ICE candidate priority. */
#define NETHERNET_STUN_ATTRIBUTE_USE_CANDIDATE       0x0025u /**< ICE nomination flag. */
#define NETHERNET_STUN_ATTRIBUTE_FINGERPRINT         0x8028u /**< CRC-32 of the preceding message. */
#define NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLED      0x8029u /**< Tie breaker of a controlled agent. */
#define NETHERNET_STUN_ATTRIBUTE_ICE_CONTROLLING     0x802au /**< Tie breaker of a controlling agent. */

/** @brief Address families of the address attributes. */
#define NETHERNET_STUN_FAMILY_IPV4 0x01u
#define NETHERNET_STUN_FAMILY_IPV6 0x02u

#define NETHERNET_STUN_ERROR_BAD_REQUEST   400u /**< Malformed request. */
#define NETHERNET_STUN_ERROR_UNAUTHORIZED  401u /**< Missing or wrong credentials. */
#define NETHERNET_STUN_ERROR_ROLE_CONFLICT 487u /**< Both ICE agents claim the same role. */

#define NETHERNET_STUN_REASON_ROLE_CONFLICT "Role Conflict" /**< Reason phrase of NETHERNET_STUN_ERROR_ROLE_CONFLICT. */

#endif /* NETHERNET_TRANSPORT_ICE_STUN_CONSTANTS_H */
