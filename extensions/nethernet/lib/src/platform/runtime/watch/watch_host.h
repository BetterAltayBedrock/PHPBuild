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
 * @file watch_host.h
 * @brief Platform state shared by the watches of a runtime.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_HOST_H
#define NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_HOST_H

#include "nethernet/allocator.h"

/** @brief State a platform keeps for all the watches of one runtime; none on Linux. */
typedef struct nethernet_watch_host nethernet_watch_host;

/**
 * @brief Frees the state; null is ignored.
 *
 * @param host      State created by the first watch of the runtime.
 * @param allocator Provider it came from.
 * @note Called once the loops of the runtime are destroyed.
 */
void nethernet_watch_host_destroy(nethernet_watch_host *host, const nethernet_allocator *allocator);

#endif /* NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_HOST_H */
