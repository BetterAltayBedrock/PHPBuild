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
 * @file ice_credentials.h
 * @brief ICE username fragment and password.
 */

#ifndef NETHERNET_TRANSPORT_ICE_ICE_CREDENTIALS_H
#define NETHERNET_TRANSPORT_ICE_ICE_CREDENTIALS_H

#include "nethernet/status.h"

#define NETHERNET_ICE_UFRAG_LIMIT    32u /**< Longest accepted username fragment, without terminator. */
#define NETHERNET_ICE_PASSWORD_LIMIT 64u /**< Longest accepted password, without terminator. */

/** @brief Credentials of one side of an ICE session, as exchanged in the SDP. */
typedef struct nethernet_ice_credentials {
    char ufrag[NETHERNET_ICE_UFRAG_LIMIT + 1];       /**< Null-terminated username fragment. */
    char password[NETHERNET_ICE_PASSWORD_LIMIT + 1]; /**< Null-terminated password. */
} nethernet_ice_credentials;

/**
 * @brief Generates random credentials: an 8-character fragment and a 24-character password.
 *
 * @param out_credentials Receives the credentials.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_ice_credentials_generate(nethernet_ice_credentials *out_credentials);

/**
 * @brief Copies credentials received from the peer after checking their syntax.
 *
 * The fragment needs 4 and the password 22 characters at least, all from the ice-char set
 * (letters, digits, "+" and "/").
 *
 * @param ufrag           Null-terminated fragment.
 * @param password        Null-terminated password.
 * @param out_credentials Receives the copy.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_ice_credentials_set(const char *ufrag, const char *password,
                                               nethernet_ice_credentials *out_credentials);

#endif /* NETHERNET_TRANSPORT_ICE_ICE_CREDENTIALS_H */
