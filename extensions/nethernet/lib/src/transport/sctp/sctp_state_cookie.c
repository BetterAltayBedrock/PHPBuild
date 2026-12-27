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
 * @file sctp_state_cookie.c
 * @brief State cookie of the association handshake.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/sctp/sctp_state_cookie.h"

#include "core/encoding/byte_reader.h"
#include "core/encoding/byte_writer.h"

enum { cookie_body_size = NETHERNET_SCTP_COOKIE_SIZE - NETHERNET_SHA1_SIZE, cookie_version = 1 };

nethernet_status nethernet_sctp_state_cookie_seal(const nethernet_hmac_key *key,
                                                  const nethernet_sctp_state_cookie *cookie,
                                                  uint8_t out[NETHERNET_SCTP_COOKIE_SIZE])
{
    nethernet_byte_writer writer;
    nethernet_byte_writer_init(&writer, out, cookie_body_size);
    nethernet_byte_writer_u8(&writer, cookie_version);
    nethernet_byte_writer_u8(&writer,
                             (uint8_t)((cookie->peer_forward_tsn ? 1u : 0u) | (cookie->peer_reconfig ? 2u : 0u)));
    nethernet_byte_writer_u16be(&writer, 0);
    nethernet_byte_writer_u64be(&writer, cookie->created_ms);
    nethernet_byte_writer_u32be(&writer, cookie->local_tag);
    nethernet_byte_writer_u32be(&writer, cookie->peer_tag);
    nethernet_byte_writer_u32be(&writer, cookie->local_tsn);
    nethernet_byte_writer_u32be(&writer, cookie->peer_tsn);
    nethernet_byte_writer_u32be(&writer, cookie->peer_window);
    nethernet_byte_writer_u16be(&writer, cookie->outbound);
    nethernet_byte_writer_u16be(&writer, cookie->inbound);

    return nethernet_hmac_key_compute(key, out, cookie_body_size, out + cookie_body_size);
}

nethernet_status nethernet_sctp_state_cookie_open(const nethernet_hmac_key *key, const uint8_t *data, const size_t size,
                                                  nethernet_sctp_state_cookie *out)
{
    if (size != NETHERNET_SCTP_COOKIE_SIZE || data[0] != cookie_version) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (!nethernet_hmac_key_verify(key, data, cookie_body_size, data + cookie_body_size)) {
        return NETHERNET_STATUS_AUTH_FAILED;
    }

    nethernet_byte_reader reader;
    nethernet_byte_reader_init(&reader, data, cookie_body_size);
    nethernet_byte_reader_skip(&reader, 1);
    const uint8_t flags = nethernet_byte_reader_u8(&reader);
    nethernet_byte_reader_skip(&reader, 2);
    out->peer_forward_tsn = (flags & 1u) != 0;
    out->peer_reconfig = (flags & 2u) != 0;
    out->created_ms = nethernet_byte_reader_u64be(&reader);
    out->local_tag = nethernet_byte_reader_u32be(&reader);
    out->peer_tag = nethernet_byte_reader_u32be(&reader);
    out->local_tsn = nethernet_byte_reader_u32be(&reader);
    out->peer_tsn = nethernet_byte_reader_u32be(&reader);
    out->peer_window = nethernet_byte_reader_u32be(&reader);
    out->outbound = nethernet_byte_reader_u16be(&reader);
    out->inbound = nethernet_byte_reader_u16be(&reader);

    return NETHERNET_STATUS_OK;
}
