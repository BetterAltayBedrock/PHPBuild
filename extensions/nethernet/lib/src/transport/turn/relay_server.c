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
 * @file relay_server.c
 * @brief TURN server an allocation is requested from.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/turn/relay_server.h"

#include <string.h>

#include "core/encoding/bounded_text.h"

nethernet_status nethernet_relay_server_parse(const char *url, const char *username, const char *password,
                                              nethernet_relay_server *out)
{
    memset(out, 0, sizeof(*out));

    if (url == NULL || username == NULL || password == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const size_t username_size = nethernet_bounded_length(username, NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1);
    const size_t password_size = nethernet_bounded_length(password, NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT + 1);

    if (username_size > NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT || password_size > NETHERNET_TURN_CREDENTIAL_TEXT_LIMIT ||
        nethernet_ice_server_url_parse(url, &out->url) != NETHERNET_STATUS_OK || !out->url.relay) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    memcpy(out->username, username, username_size);
    memcpy(out->password, password, password_size);

    return NETHERNET_STATUS_OK;
}

nethernet_status nethernet_relay_server_load(const nethernet_allocator *allocator,
                                             const nethernet_turn_server *settings, nethernet_relay_server *out,
                                             nethernet_tls_profile **out_profile)
{
    *out_profile = NULL;
    nethernet_status status = nethernet_relay_server_parse(settings->url, settings->username, settings->password, out);

    const bool datagram = out->url.transport == NETHERNET_ICE_TRANSPORT_DTLS;

    if (status != NETHERNET_STATUS_OK || (out->url.transport != NETHERNET_ICE_TRANSPORT_TLS && !datagram) ||
        settings->trust_anchors_pem == NULL) {
        return status;
    }

    const size_t anchors_size = nethernet_bounded_length(settings->trust_anchors_pem, NETHERNET_PEM_TEXT_LIMIT + 1);

    if (anchors_size > NETHERNET_PEM_TEXT_LIMIT) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    status = datagram ? nethernet_tls_profile_create_datagram_client(allocator, settings->trust_anchors_pem,
                                                                     anchors_size, out_profile)
                      : nethernet_tls_profile_create_client(allocator, settings->trust_anchors_pem, anchors_size,
                                                            out_profile);
    out->tls = *out_profile;

    return status;
}
