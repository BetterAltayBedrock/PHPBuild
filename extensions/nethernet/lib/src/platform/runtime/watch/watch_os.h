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
 * @file watch_os.h
 * @brief Fields of a watch shared by its variants, and the functions each platform implements.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_OS_H
#define NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_OS_H

#include <stdint.h>

#include "nethernet/watch.h"
#include "platform/runtime/watch/watch_host.h"
#include "platform/runtime/worker.h"

/** @brief Platform part of a watch. */
typedef struct nethernet_watch_os nethernet_watch_os;

struct nethernet_watch {
    nethernet_worker *worker;             /**< Loop of the runtime. */
    nethernet_watch_host **host;          /**< Slot of the platform state of the runtime. */
    const nethernet_allocator *allocator; /**< Provider of the watch. */
    nethernet_os_handle handle;           /**< Watched handle. */
    nethernet_watch_function function;    /**< Receives the readiness. */
    void *user;                           /**< Passed to @c function. */
    uint32_t interest;                    /**< Conditions of interest. */
    nethernet_watch_os *os;               /**< Platform part. */
};

/**
 * @brief Prepares the platform part of a watch whose common fields are set.
 *
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT, NETHERNET_STATUS_OUT_OF_MEMORY or
 * NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_watch_os_open(nethernet_watch *watch);

/** @brief Applies @c interest, which the caller just changed. */
nethernet_status nethernet_watch_os_apply(nethernet_watch *watch);

/** @brief Stops the watch and frees it, now or once no operation of the platform refers to it. */
void nethernet_watch_os_close(nethernet_watch *watch);

/** @brief Calls the function of a watch with readiness masked by its interest; skips an empty mask. */
void nethernet_watch_report(nethernet_watch *watch, uint32_t ready);

#endif /* NETHERNET_PLATFORM_RUNTIME_WATCH_WATCH_OS_H */
