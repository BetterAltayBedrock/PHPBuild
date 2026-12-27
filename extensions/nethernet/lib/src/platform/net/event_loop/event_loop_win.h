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
 * @file event_loop_win.h
 * @brief Completion interface of the Windows event loop, used by the Windows socket variants.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_WIN_H
#define NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_WIN_H

#include <winsock2.h>
#include <windows.h>

#include "platform/net/event_loop/event_loop.h"

/** @brief Overlapped operation whose completion is dispatched by the loop. */
typedef struct nethernet_completion {
    OVERLAPPED overlapped; /**< Passed to the overlapped call; must be the first member. */

    /**
     * @brief Called when the operation completes, fails or is cancelled.
     *
     * @param completion This record.
     * @param bytes      Bytes transferred.
     * @param status     NETHERNET_STATUS_OK, NETHERNET_STATUS_CLOSED when cancelled, NETHERNET_STATUS_MESSAGE_TOO_LARGE
     *                   for a truncated datagram, or the mapped failure.
     */
    void (*on_complete)(struct nethernet_completion *completion, DWORD bytes, nethernet_status status);
} nethernet_completion;

/**
 * @brief Associates a socket with the completion port of the loop.
 *
 * @param loop   Loop.
 * @param socket Overlapped socket.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_event_loop_win_attach(nethernet_event_loop *loop, SOCKET socket);

/**
 * @brief Counts an overlapped operation that will deliver a completion, so that destroying the loop waits for it.
 *
 * @param loop Loop the socket is attached to.
 */
void nethernet_event_loop_win_issued(nethernet_event_loop *loop);

/**
 * @brief Clears a completion record before it is passed to an overlapped call.
 *
 * @param completion Record to reset; its handler is kept.
 */
void nethernet_completion_reset(nethernet_completion *completion);

/**
 * @brief Maps a Winsock error code to a status.
 *
 * @param error Value of WSAGetLastError().
 * @return Matching status; NETHERNET_STATUS_SYSTEM_FAILURE when no closer status exists.
 */
nethernet_status nethernet_event_loop_win_status_from_error(int error);

#endif /* NETHERNET_PLATFORM_NET_EVENT_LOOP_EVENT_LOOP_WIN_H */
