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
 * @file http_names.h
 * @brief Names of HTTP/1.1 (RFC 9110 and 9112): methods, media types and the text of message heads.
 */

#ifndef NETHERNET_WEB_HTTP_HTTP_NAMES_H
#define NETHERNET_WEB_HTTP_HTTP_NAMES_H

/** @brief Request methods. */
#define NETHERNET_HTTP_METHOD_GET  "GET"
#define NETHERNET_HTTP_METHOD_POST "POST"
#define NETHERNET_HTTP_METHOD_PUT  "PUT"

/** @brief Media types of the bodies sent to web services. */
#define NETHERNET_HTTP_MEDIA_JSON "application/json"
#define NETHERNET_HTTP_MEDIA_FORM "application/x-www-form-urlencoded"

/** @brief Header fields. */
#define NETHERNET_HTTP_HEADER_ACCEPT            "Accept"
#define NETHERNET_HTTP_HEADER_AUTHORIZATION     "Authorization"
#define NETHERNET_HTTP_HEADER_CONTENT_LENGTH    "Content-Length"
#define NETHERNET_HTTP_HEADER_CONTENT_TYPE      "Content-Type"
#define NETHERNET_HTTP_HEADER_TRANSFER_ENCODING "Transfer-Encoding"

/** @brief Pieces of a message head. */
#define NETHERNET_HTTP_VERSION  "HTTP/1.1"
#define NETHERNET_HTTP_AGENT    "libnethernet" /**< This library in the User-Agent and Server fields. */
#define NETHERNET_HTTP_LINE_END "\r\n"
#define NETHERNET_HTTP_HEAD_END NETHERNET_HTTP_LINE_END NETHERNET_HTTP_LINE_END

/** @brief End of a request line and start of its Host field. */
#define NETHERNET_HTTP_REQUEST_LINE_END " " NETHERNET_HTTP_VERSION NETHERNET_HTTP_LINE_END "Host: "

/** @brief Header line that asks for JSON. */
#define NETHERNET_HTTP_ACCEPT_JSON                                                                                     \
    NETHERNET_HTTP_HEADER_ACCEPT ": " NETHERNET_HTTP_MEDIA_JSON NETHERNET_HTTP_LINE_END

/** @brief Header line that authorizes a request; a printf format with the credentials as its argument. */
#define NETHERNET_HTTP_AUTHORIZATION_FORMAT NETHERNET_HTTP_HEADER_AUTHORIZATION ": %s" NETHERNET_HTTP_LINE_END

#endif /* NETHERNET_WEB_HTTP_HTTP_NAMES_H */
