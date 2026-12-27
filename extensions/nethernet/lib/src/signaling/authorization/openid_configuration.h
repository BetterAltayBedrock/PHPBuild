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
 * @file openid_configuration.h
 * @brief Reader of an OpenID Connect provider configuration.
 */

#ifndef NETHERNET_SIGNALING_AUTHORIZATION_OPENID_CONFIGURATION_H
#define NETHERNET_SIGNALING_AUTHORIZATION_OPENID_CONFIGURATION_H

#include <stddef.h>

#include "nethernet/status.h"

#define NETHERNET_OPENID_URL_LIMIT 512u /**< Longest issuer or key set address kept. */

/** @brief Values used from the configuration. */
typedef struct nethernet_openid_configuration {
    char issuer[NETHERNET_OPENID_URL_LIMIT + 1];   /**< Value of "issuer". */
    char jwks_uri[NETHERNET_OPENID_URL_LIMIT + 1]; /**< Value of "jwks_uri", the address of the signing keys. */
} nethernet_openid_configuration;

/**
 * @brief Reads the issuer and the key set address of a configuration document.
 *
 * @param text Document.
 * @param size Document size.
 * @param out  Receives the values.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_openid_configuration_read(const char *text, size_t size,
                                                     nethernet_openid_configuration *out);

#endif /* NETHERNET_SIGNALING_AUTHORIZATION_OPENID_CONFIGURATION_H */
