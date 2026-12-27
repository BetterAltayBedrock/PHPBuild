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
 * @file socket_address.c
 * @brief Conversion between nethernet_address and the operating system socket address.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/net/socket_address/socket_address.h"

#include <string.h>

#include "platform/net/socket_address/socket_address_os.h"

static const uint8_t socket_address_mapped_prefix[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff};

nethernet_status nethernet_socket_address_from_address(const nethernet_address *address,
                                                       const nethernet_address_family socket_family,
                                                       nethernet_socket_address *out_address)
{
    if (address->family == NETHERNET_ADDRESS_IPV4 && socket_family == NETHERNET_ADDRESS_IPV4) {
        nethernet_socket_address_os_set_ipv4(out_address, address->ip, address->port);

        return NETHERNET_STATUS_OK;
    }

    if (address->family == NETHERNET_ADDRESS_IPV4 && socket_family == NETHERNET_ADDRESS_IPV6) {
        uint8_t mapped[16];
        memcpy(mapped, socket_address_mapped_prefix, sizeof(socket_address_mapped_prefix));
        memcpy(mapped + 12, address->ip, 4);
        nethernet_socket_address_os_set_ipv6(out_address, mapped, address->port, 0);

        return NETHERNET_STATUS_OK;
    }

    if (address->family == NETHERNET_ADDRESS_IPV6 && socket_family == NETHERNET_ADDRESS_IPV6) {
        nethernet_socket_address_os_set_ipv6(out_address, address->ip, address->port, address->scope_id);

        return NETHERNET_STATUS_OK;
    }

    return NETHERNET_STATUS_INVALID_ARGUMENT;
}

nethernet_status nethernet_socket_address_to_address(const nethernet_socket_address *address,
                                                     nethernet_address *out_address)
{
    const nethernet_status status = nethernet_socket_address_os_read(address, out_address);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    if (out_address->family == NETHERNET_ADDRESS_IPV6 &&
        memcmp(out_address->ip, socket_address_mapped_prefix, sizeof(socket_address_mapped_prefix)) == 0) {
        uint8_t ipv4[4];
        memcpy(ipv4, out_address->ip + 12, 4);
        memset(out_address->ip, 0, sizeof(out_address->ip));
        memcpy(out_address->ip, ipv4, 4);
        out_address->family = NETHERNET_ADDRESS_IPV4;
        out_address->scope_id = 0;
    }

    return NETHERNET_STATUS_OK;
}
