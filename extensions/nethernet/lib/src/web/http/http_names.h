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
 * @file http_names.h
 * @brief Names of HTTP/1.1 (RFC 9110 and 9112): methods, media types and the text of message heads.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
