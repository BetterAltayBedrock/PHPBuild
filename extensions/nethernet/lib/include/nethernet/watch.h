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
 * @file watch.h
 * @brief Readiness of descriptors and sockets the application owns, reported by nethernet_runtime_poll().
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_WATCH_H
#define NETHERNET_WATCH_H

#include <stdint.h>

#include "nethernet/linkage.h"
#include "nethernet/runtime.h"
#include "nethernet/status.h"

NETHERNET_EXTERN_C_BEGIN

#define NETHERNET_WATCH_READABLE 0x1u /**< Data, a connection, the end of the stream or an error can be read. */
#define NETHERNET_WATCH_WRITABLE 0x2u /**< Data can be written without blocking, or the peer is gone. */

/** @brief Descriptor on Linux, SOCKET on Windows. */
typedef uintptr_t nethernet_os_handle;

/** @brief Opaque watch handle. */
typedef struct nethernet_watch nethernet_watch;

/**
 * @brief Called in each poll while the handle is ready for a condition of interest.
 *
 * @param watch Watch.
 * @param ready NETHERNET_WATCH_READABLE and/or NETHERNET_WATCH_WRITABLE; a hang-up or an error reports both.
 * @param user  Value given to nethernet_watch_create().
 * @note The watch may be changed or destroyed from here.
 */
typedef void (*nethernet_watch_function)(nethernet_watch *watch, uint32_t ready, void *user);

/**
 * @brief Starts watching a handle, with no condition of interest yet.
 *
 * On Linux any descriptor epoll accepts can be watched; a regular file, which is always ready, is reported in every
 * poll. On Windows only sockets can be watched.
 *
 * @param runtime   Caller-driven runtime (worker_count zero).
 * @param handle    Non-blocking descriptor or socket; it stays the application's, and must stay open until the watch
 *                  is destroyed.
 * @param function  Called with the readiness.
 * @param user      Passed to @p function.
 * @param out_watch Receives the watch.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT for a handle that cannot be watched,
 *         NETHERNET_STATUS_INVALID_STATE for a runtime with workers, NETHERNET_STATUS_OUT_OF_MEMORY or
 *         NETHERNET_STATUS_SYSTEM_FAILURE.
 * @note Every watch function is called on the thread that calls nethernet_runtime_poll().
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_watch_create(nethernet_runtime *runtime,
                                                                          nethernet_os_handle handle,
                                                                          nethernet_watch_function function, void *user,
                                                                          nethernet_watch **out_watch);

/**
 * @brief Sets the conditions of interest.
 *
 * @param watch    Watch.
 * @param interest NETHERNET_WATCH_READABLE and/or NETHERNET_WATCH_WRITABLE; zero pauses the watch.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
NETHERNET_NODISCARD NETHERNET_API nethernet_status nethernet_watch_set(nethernet_watch *watch, uint32_t interest);

/** @brief Returns the conditions of interest. */
NETHERNET_API uint32_t nethernet_watch_interest(const nethernet_watch *watch);

/**
 * @brief Stops watching and frees the watch; null is ignored. Allowed from its own function; required before the
 *        handle is closed and before the runtime is destroyed.
 */
NETHERNET_API void nethernet_watch_destroy(nethernet_watch *watch);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_WATCH_H */
