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
 * @file http_url.c
 * @brief Absolute http and https URLs split into the parts a request needs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "web/http/http_url.h"

#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"

/* Consumes @p prefix when the text begins with it. */
static bool url_skip_prefix(const char **cursor, const char *prefix, const size_t size)
{
    if (strncmp(*cursor, prefix, size) != 0) {
        return false;
    }

    *cursor += size;

    return true;
}

static bool url_scheme(const char **cursor, nethernet_http_url *out)
{
    if (url_skip_prefix(cursor, NETHERNET_URL_PREFIX_HTTPS, NETHERNET_LITERAL_LENGTH(NETHERNET_URL_PREFIX_HTTPS))) {
        out->https = true;
        out->port = NETHERNET_URL_PORT_HTTPS;

        return true;
    }

    if (url_skip_prefix(cursor, NETHERNET_URL_PREFIX_HTTP, NETHERNET_LITERAL_LENGTH(NETHERNET_URL_PREFIX_HTTP))) {
        out->https = false;
        out->port = NETHERNET_URL_PORT_HTTP;

        return true;
    }

    return false;
}

static bool url_host_character(const char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') || character == '-' || character == '.' || character == '_';
}

static bool url_port(const char *text, const size_t size, uint16_t *out)
{
    uint64_t value = 0;

    if (size == 0 || size > 5 || !nethernet_decimal_parse_u64(text, size, 65535, &value) || value == 0) {
        return false;
    }

    *out = (uint16_t)value;

    return true;
}

static bool url_host_valid(const char *host, const size_t size, const bool bracketed)
{
    for (size_t index = 0; index < size; ++index) {
        const char character = host[index];
        const bool literal = bracketed && (character == ':' || character == '%');

        if (!url_host_character(character) && !literal) {
            return false;
        }
    }

    return true;
}

static bool url_authority(const char *text, const size_t size, nethernet_http_url *out)
{
    const char *host = text;
    size_t host_size;
    const char *port;
    const bool bracketed = size > 0 && text[0] == '[';

    if (bracketed) {
        const char *close = memchr(text, ']', size);

        if (close == NULL) {
            return false;
        }

        host = text + 1;
        host_size = (size_t)(close - host);
        port = close + 1 < text + size ? close + 1 : NULL;

        if (port != NULL && *port != ':') {
            return false;
        }
    } else {
        port = memchr(text, ':', size);
        host_size = port != NULL ? (size_t)(port - text) : size;
    }

    if (!url_host_valid(host, host_size, bracketed)) {
        return false;
    }

    if (host_size == 0 || host_size > NETHERNET_HTTP_URL_HOST_LIMIT ||
        (port != NULL && !url_port(port + 1, (size_t)(text + size - port - 1), &out->port))) {
        return false;
    }

    memcpy(out->host, host, host_size);
    out->host[host_size] = '\0';
    memcpy(out->authority, text, size);
    out->authority[size] = '\0';

    return true;
}

nethernet_status nethernet_http_url_parse(const char *text, nethernet_http_url *out)
{
    memset(out, 0, sizeof(*out));
    const char *cursor = text;

    if (text == NULL || !url_scheme(&cursor, out)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t authority_size = strcspn(cursor, "/?#");

    if (memchr(cursor, '@', authority_size) != NULL || authority_size >= sizeof(out->authority) ||
        !url_authority(cursor, authority_size, out)) {
        return NETHERNET_STATUS_MALFORMED;
    }

    cursor += authority_size;
    const size_t target_size = strcspn(cursor, "#");

    if (target_size > NETHERNET_HTTP_URL_TARGET_LIMIT - 1) {
        return NETHERNET_STATUS_MALFORMED;
    }

    for (size_t index = 0; index < target_size; ++index) {
        const unsigned char character = (unsigned char)cursor[index];

        if (character <= 0x20 || character >= 0x7f) {
            return NETHERNET_STATUS_MALFORMED;
        }
    }

    if (target_size == 0 || cursor[0] != '/') {
        out->target[0] = '/';
        memcpy(out->target + 1, cursor, target_size);
        out->target[target_size + 1] = '\0';
    } else {
        memcpy(out->target, cursor, target_size);
        out->target[target_size] = '\0';
    }

    return NETHERNET_STATUS_OK;
}

bool nethernet_http_url_is_https(const char *text)
{
    return strncmp(text, NETHERNET_URL_PREFIX_HTTPS, NETHERNET_LITERAL_LENGTH(NETHERNET_URL_PREFIX_HTTPS)) == 0;
}
