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
 * @file openid_configuration.h
 * @brief Reader of an OpenID Connect provider configuration.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
