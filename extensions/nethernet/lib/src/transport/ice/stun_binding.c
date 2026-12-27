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
 * @file stun_binding.c
 * @brief Binding transactions with a STUN server.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "transport/ice/stun_binding.h"

#include <string.h>

#include "transport/ice/stun_message.h"
#include "transport/ice/stun_writer.h"

nethernet_status nethernet_stun_binding_request_write(const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE],
                                                      uint8_t out[NETHERNET_STUN_BINDING_REQUEST_SIZE])
{
    nethernet_stun_writer writer;
    size_t size = 0;
    nethernet_stun_writer_begin(&writer, out, NETHERNET_STUN_BINDING_REQUEST_SIZE, NETHERNET_STUN_BINDING_REQUEST,
                                transaction_id);

    return nethernet_stun_writer_finish(&writer, true, &size);
}

bool nethernet_stun_binding_is_response(const uint8_t *data, const size_t size)
{
    if (!nethernet_stun_message_is_stun(data, size)) {
        return false;
    }

    const uint16_t type = (uint16_t)((unsigned int)data[0] << 8 | data[1]);

    return type == NETHERNET_STUN_BINDING_SUCCESS || type == NETHERNET_STUN_BINDING_ERROR;
}

nethernet_status nethernet_stun_binding_response_read(const uint8_t *data, const size_t size,
                                                      const uint8_t transaction_id[NETHERNET_STUN_TRANSACTION_ID_SIZE],
                                                      nethernet_address *out_mapped_address)
{
    nethernet_stun_message message;

    if (nethernet_stun_message_parse(data, size, &message) != NETHERNET_STATUS_OK) {
        return NETHERNET_STATUS_MALFORMED;
    }

    if (memcmp(message.transaction_id, transaction_id, NETHERNET_STUN_TRANSACTION_ID_SIZE) != 0) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    if (message.type == NETHERNET_STUN_BINDING_ERROR) {
        return NETHERNET_STATUS_CONNECTION_REFUSED;
    }

    if (message.type != NETHERNET_STUN_BINDING_SUCCESS) {
        return NETHERNET_STATUS_MALFORMED;
    }

    return nethernet_stun_message_read_xor_address(&message, NETHERNET_STUN_ATTRIBUTE_XOR_MAPPED_ADDRESS,
                                                   out_mapped_address) == NETHERNET_STATUS_OK
               ? NETHERNET_STATUS_OK
               : NETHERNET_STATUS_MALFORMED;
}
