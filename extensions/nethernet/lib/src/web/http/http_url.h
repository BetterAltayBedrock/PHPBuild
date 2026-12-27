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
 * @file http_url.h
 * @brief Absolute http and https URLs split into the parts a request needs.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_URL_H
#define NETHERNET_WEB_HTTP_HTTP_URL_H

#include <stdbool.h>
#include <stdint.h>

#include "nethernet/status.h"

/** @brief Schemes of the URLs the library reads, and the mark that separates a scheme from its authority. */
#define NETHERNET_URL_SCHEME_HTTP  "http"
#define NETHERNET_URL_SCHEME_HTTPS "https"
#define NETHERNET_URL_SCHEME_WS    "ws"
#define NETHERNET_URL_SCHEME_WSS   "wss"
#define NETHERNET_URL_AUTHORITY    "://"

/** @brief Prefixes of absolute URLs. */
#define NETHERNET_URL_PREFIX_HTTP  NETHERNET_URL_SCHEME_HTTP NETHERNET_URL_AUTHORITY
#define NETHERNET_URL_PREFIX_HTTPS NETHERNET_URL_SCHEME_HTTPS NETHERNET_URL_AUTHORITY
#define NETHERNET_URL_PREFIX_WS    NETHERNET_URL_SCHEME_WS NETHERNET_URL_AUTHORITY
#define NETHERNET_URL_PREFIX_WSS   NETHERNET_URL_SCHEME_WSS NETHERNET_URL_AUTHORITY

/** @brief Default ports of the two HTTP schemes. */
#define NETHERNET_URL_PORT_HTTP  80u
#define NETHERNET_URL_PORT_HTTPS 443u

#define NETHERNET_HTTP_URL_HOST_LIMIT   253u  /**< Longest host accepted. */
#define NETHERNET_HTTP_URL_TARGET_LIMIT 2048u /**< Longest path and query accepted. */

/** @brief Parsed URL. */
typedef struct nethernet_http_url {
    bool https;                                        /**< Scheme is https. */
    uint16_t port;                                     /**< Explicit port, or 80 or 443 by scheme. */
    char host[NETHERNET_HTTP_URL_HOST_LIMIT + 1];      /**< Host name or address literal, IPv6 without brackets. */
    char authority[NETHERNET_HTTP_URL_HOST_LIMIT + 9]; /**< Value of the Host header: host and any explicit port. */
    char target[NETHERNET_HTTP_URL_TARGET_LIMIT + 1];  /**< Path and query; "/" when the URL has none. */
} nethernet_http_url;

/**
 * @brief Parses "http://" or "https://" URLs; user information is refused and a fragment is dropped.
 *
 * @param text Terminated URL.
 * @param out  Receives the parts.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_MALFORMED.
 */
nethernet_status nethernet_http_url_parse(const char *text, nethernet_http_url *out);

/** @brief Returns true when the text begins with "https://". */
bool nethernet_http_url_is_https(const char *text);

#endif /* NETHERNET_WEB_HTTP_HTTP_URL_H */
