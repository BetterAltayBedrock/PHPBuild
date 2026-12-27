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
 * @file network_stack_win.c
 * @brief Windows variant of the network stack: Winsock start-up and clean-up.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <winsock2.h>

#include "platform/net/network_stack/network_stack_os.h"
#include "platform/net/winsock_constants_win.h"

nethernet_status nethernet_network_stack_os_acquire(void)
{
    /* WSAStartup and WSACleanup are reference counted by Winsock itself. */
    WSADATA data;

    return WSAStartup(NETHERNET_WINSOCK_VERSION_2_2, &data) == 0 ? NETHERNET_STATUS_OK
                                                                 : NETHERNET_STATUS_SYSTEM_FAILURE;
}

void nethernet_network_stack_os_release(void)
{
    WSACleanup();
}
