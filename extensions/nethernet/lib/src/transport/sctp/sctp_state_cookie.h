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
 * @file sctp_state_cookie.h
 * @brief State cookie of the association handshake, authenticated with HMAC-SHA1.
 */

#ifndef NETHERNET_TRANSPORT_SCTP_SCTP_STATE_COOKIE_H
#define NETHERNET_TRANSPORT_SCTP_SCTP_STATE_COOKIE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "security/crypto/hmac_key.h"

/** @brief Size of a sealed cookie. */
#define NETHERNET_SCTP_COOKIE_SIZE 56u

/** @brief Association parameters carried by the cookie. */
typedef struct nethernet_sctp_state_cookie {
    uint64_t created_ms;   /**< Creation time. */
    uint32_t local_tag;    /**< Tag of the side that issued the cookie. */
    uint32_t peer_tag;     /**< Tag of the side that sent the INIT. */
    uint32_t local_tsn;    /**< Initial TSN of the issuer. */
    uint32_t peer_tsn;     /**< Initial TSN of the INIT sender. */
    uint32_t peer_window;  /**< Receiver window of the INIT sender. */
    uint16_t outbound;     /**< Streams the issuer may send on. */
    uint16_t inbound;      /**< Streams the issuer accepts. */
    bool peer_forward_tsn; /**< INIT sender supports partial reliability. */
    bool peer_reconfig;    /**< INIT sender supports stream reconfiguration. */
} nethernet_sctp_state_cookie;

/**
 * @brief Serializes and authenticates a cookie.
 *
 * @param key    Secret of the issuer.
 * @param cookie Parameters.
 * @param out    Receives NETHERNET_SCTP_COOKIE_SIZE bytes.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_sctp_state_cookie_seal(const nethernet_hmac_key *key,
                                                  const nethernet_sctp_state_cookie *cookie,
                                                  uint8_t out[NETHERNET_SCTP_COOKIE_SIZE]);

/**
 * @brief Authenticates and decodes a cookie.
 *
 * @param key  Secret of the issuer.
 * @param data Cookie bytes.
 * @param size Cookie size.
 * @param out  Receives the parameters.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_MALFORMED or NETHERNET_STATUS_AUTH_FAILED.
 */
nethernet_status nethernet_sctp_state_cookie_open(const nethernet_hmac_key *key, const uint8_t *data, size_t size,
                                                  nethernet_sctp_state_cookie *out);

#endif /* NETHERNET_TRANSPORT_SCTP_SCTP_STATE_COOKIE_H */
