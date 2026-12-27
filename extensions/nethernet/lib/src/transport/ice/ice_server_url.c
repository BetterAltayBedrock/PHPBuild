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
 * @file ice_server_url.c
 * @brief Reading of STUN and TURN server URLs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/ice/ice_server_url.h"

#include <stdbool.h>
#include <string.h>

#include "core/encoding/bounded_text.h"
#include "core/encoding/decimal_text.h"

#define ICE_SERVER_SCHEME_STUN     "stun:"
#define ICE_SERVER_SCHEME_TURN     "turn:"
#define ICE_SERVER_SCHEME_TURNS    "turns:"
#define ICE_SERVER_QUERY_TRANSPORT "?transport="
#define ICE_SERVER_TRANSPORT_UDP   "udp"
#define ICE_SERVER_TRANSPORT_TCP   "tcp"
#define ICE_SERVER_SCHEME_LIMIT    6u
#define ICE_SERVER_URL_LIMIT       (ICE_SERVER_SCHEME_LIMIT + NETHERNET_ICE_SERVER_HOST_LIMIT + 32u)

/* Scheme of a URL and what it implies. */
typedef struct ice_server_scheme {
    const char *prefix;                /* Scheme with its colon. */
    size_t size;                       /* Prefix size. */
    bool relay;                        /* TURN rather than STUN. */
    nethernet_ice_transport transport; /* Transport without a query. */
    uint16_t port;                     /* Port without one in the URL. */
} ice_server_scheme;

static const ice_server_scheme ice_server_schemes[] = {
    {
        .prefix = ICE_SERVER_SCHEME_STUN,
        .size = sizeof(ICE_SERVER_SCHEME_STUN) - 1,
        .relay = false,
        .transport = NETHERNET_ICE_TRANSPORT_UDP,
        .port = NETHERNET_ICE_SERVER_DEFAULT_PORT,
    },
    {
        .prefix = ICE_SERVER_SCHEME_TURN,
        .size = sizeof(ICE_SERVER_SCHEME_TURN) - 1,
        .relay = true,
        .transport = NETHERNET_ICE_TRANSPORT_UDP,
        .port = NETHERNET_ICE_SERVER_DEFAULT_PORT,
    },
    {
        .prefix = ICE_SERVER_SCHEME_TURNS,
        .size = sizeof(ICE_SERVER_SCHEME_TURNS) - 1,
        .relay = true,
        .transport = NETHERNET_ICE_TRANSPORT_TLS,
        .port = NETHERNET_ICE_SERVER_DEFAULT_TLS_PORT,
    },
};

static const ice_server_scheme *url_scheme(const char *url, const size_t size)
{
    for (size_t index = 0; index < sizeof(ice_server_schemes) / sizeof(ice_server_schemes[0]); ++index) {
        const ice_server_scheme *scheme = &ice_server_schemes[index];

        if (size >= scheme->size && memcmp(url, scheme->prefix, scheme->size) == 0) {
            return scheme;
        }
    }

    return NULL;
}

static bool url_read_port(const char *text, const size_t size, uint16_t *out_port)
{
    uint64_t value = 0;

    if (size == 0 || size > 5 || !nethernet_decimal_parse_u64(text, size, 65535, &value) || value == 0) {
        return false;
    }

    *out_port = (uint16_t)value;

    return true;
}

/* Applies "?transport=" to the transport the scheme implies. */
static nethernet_status url_read_query(const char *query, const size_t size, const ice_server_scheme *scheme,
                                       nethernet_ice_transport *transport)
{
    static const size_t prefix = sizeof(ICE_SERVER_QUERY_TRANSPORT) - 1;

    if (!scheme->relay) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (size != prefix + 3 || memcmp(query, ICE_SERVER_QUERY_TRANSPORT, prefix) != 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const bool tcp = memcmp(query + prefix, ICE_SERVER_TRANSPORT_TCP, 3) == 0;
    const bool udp = memcmp(query + prefix, ICE_SERVER_TRANSPORT_UDP, 3) == 0;
    const bool secure = scheme->transport == NETHERNET_ICE_TRANSPORT_TLS;

    if (!tcp && !udp) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    /* "turns:" is TLS over TCP unless the URL asks for UDP, which is DTLS. */
    if (secure && udp) {
        *transport = NETHERNET_ICE_TRANSPORT_DTLS;
    } else if (tcp && !secure) {
        *transport = NETHERNET_ICE_TRANSPORT_TCP;
    }

    return NETHERNET_STATUS_OK;
}

/* Splits "host", "host:port", "[literal]" or "[literal]:port". */
static bool url_split_authority(const char *text, const size_t size, const char **out_host, size_t *out_host_size,
                                const char **out_port)
{
    *out_host = text;
    *out_host_size = size;
    *out_port = NULL;

    if (size > 0 && text[0] == '[') {
        const char *close = memchr(text, ']', size);

        if (close == NULL) {
            return false;
        }

        *out_host = text + 1;
        *out_host_size = (size_t)(close - text) - 1;
        const size_t after = (size_t)(close + 1 - text);

        if (after < size && text[after] != ':') {
            return false;
        }

        *out_port = after < size ? text + after + 1 : NULL;

        return true;
    }

    const char *colon = memchr(text, ':', size);

    if (colon != NULL) {
        *out_host_size = (size_t)(colon - text);
        *out_port = colon + 1;
    }

    return true;
}

nethernet_status nethernet_ice_server_url_parse(const char *url, nethernet_ice_server_url *out)
{
    if (url == NULL) {
        return NETHERNET_STATUS_MALFORMED;
    }

    const size_t size = nethernet_bounded_length(url, ICE_SERVER_URL_LIMIT + 1);
    const ice_server_scheme *scheme = url_scheme(url, size);

    if (size > ICE_SERVER_URL_LIMIT) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (scheme == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const char *rest = url + scheme->size;
    const size_t rest_size = size - scheme->size;
    const char *query = memchr(rest, '?', rest_size);
    const size_t authority = query != NULL ? (size_t)(query - rest) : rest_size;
    nethernet_ice_transport transport = scheme->transport;

    if (query != NULL) {
        const nethernet_status status = url_read_query(query, rest_size - authority, scheme, &transport);

        if (status != NETHERNET_STATUS_OK) {
            return status;
        }
    }

    const char *host = NULL;
    size_t host_size = 0;
    const char *port_text = NULL;
    uint16_t port = scheme->port;

    if (!url_split_authority(rest, authority, &host, &host_size, &port_text) || host_size == 0 ||
        host_size > NETHERNET_ICE_SERVER_HOST_LIMIT || memchr(host, '@', host_size) != NULL ||
        memchr(host, '/', host_size) != NULL ||
        (port_text != NULL && !url_read_port(port_text, (size_t)(rest + authority - port_text), &port))) {
        return NETHERNET_STATUS_MALFORMED;
    }

    memcpy(out->host, host, host_size);
    out->host[host_size] = '\0';
    out->port = port;
    out->transport = transport;
    out->relay = scheme->relay;

    return NETHERNET_STATUS_OK;
}

bool nethernet_ice_server_url_same(const nethernet_ice_server_url *left, const nethernet_ice_server_url *right)
{
    return left->port == right->port && left->transport == right->transport && strcmp(left->host, right->host) == 0;
}
