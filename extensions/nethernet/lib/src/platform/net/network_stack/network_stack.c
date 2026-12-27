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
 * @file network_stack.c
 * @brief Process-wide initialization of the operating system socket layer.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/net/network_stack/network_stack.h"

#include "platform/net/network_stack/network_stack_os.h"

nethernet_status nethernet_network_stack_acquire(void)
{
    return nethernet_network_stack_os_acquire();
}

void nethernet_network_stack_release(void)
{
    nethernet_network_stack_os_release();
}
