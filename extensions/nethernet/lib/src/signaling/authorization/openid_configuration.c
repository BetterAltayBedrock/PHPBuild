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
 * @file openid_configuration.c
 * @brief Reader of an OpenID Connect provider configuration.
 */

#include "signaling/authorization/openid_configuration.h"

#include <string.h>

#include "core/json/json_reader.h"
#include "web/http/http_url.h"

#define CONFIGURATION_KEY_ISSUER   "issuer"
#define CONFIGURATION_KEY_JWKS_URI "jwks_uri"

enum { configuration_token_limit = 1024 };

nethernet_status nethernet_openid_configuration_read(const char *text, const size_t size,
                                                     nethernet_openid_configuration *out)
{
    nethernet_json_token tokens[configuration_token_limit];
    nethernet_json_document document;
    size_t issuer_size = 0;
    size_t keys_size = 0;
    memset(out, 0, sizeof(*out));

    if (nethernet_json_parse(text, size, tokens, configuration_token_limit, &document) != NETHERNET_STATUS_OK ||
        !nethernet_json_string(&document, nethernet_json_member(&document, 0, CONFIGURATION_KEY_ISSUER), out->issuer,
                               sizeof(out->issuer), &issuer_size) ||
        !nethernet_json_string(&document, nethernet_json_member(&document, 0, CONFIGURATION_KEY_JWKS_URI),
                               out->jwks_uri, sizeof(out->jwks_uri), &keys_size) || issuer_size == 0 ||
        !nethernet_http_url_is_https(out->jwks_uri)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return NETHERNET_STATUS_OK;
}
