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
 * @file network_stack_os.h
 * @brief Functions each platform variant of the network stack provides.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_OS_H
#define NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_OS_H

#include "nethernet/status.h"

/** @brief Initializes the platform socket layer; reference counted by the platform. */
nethernet_status nethernet_network_stack_os_acquire(void);

/** @brief Releases one platform reference. */
void nethernet_network_stack_os_release(void);

#endif /* NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_OS_H */
