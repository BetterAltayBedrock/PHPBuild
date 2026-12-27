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
 * @file network_stack.h
 * @brief Process-wide initialization of the operating system socket layer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_H
#define NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_H

#include "nethernet/status.h"

/**
 * @brief Takes a reference on the socket layer, initializing it on first use.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 * @note Thread-safe. Every successful call is paired with nethernet_network_stack_release().
 */
nethernet_status nethernet_network_stack_acquire(void);

/**
 * @brief Drops a reference taken by nethernet_network_stack_acquire().
 *
 * @note Thread-safe.
 */
void nethernet_network_stack_release(void);

#endif /* NETHERNET_PLATFORM_NET_NETWORK_STACK_NETWORK_STACK_H */
