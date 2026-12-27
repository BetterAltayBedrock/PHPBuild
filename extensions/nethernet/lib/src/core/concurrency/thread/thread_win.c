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
 * @file thread_win.c
 * @brief Windows variant of the thread object.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <windows.h>
#include <process.h>

#include "core/concurrency/thread/thread_os.h"

static unsigned __stdcall thread_win_trampoline(void *argument)
{
    const nethernet_thread *thread = argument;

    if (thread->name[0] != '\0') {
        wchar_t wide_name[NETHERNET_THREAD_NAME_LIMIT + 1];
        const int converted = MultiByteToWideChar(CP_UTF8, 0, thread->name, -1, wide_name,
                                                  NETHERNET_THREAD_NAME_LIMIT + 1);

        if (converted > 0) {
            (void)SetThreadDescription(GetCurrentThread(), wide_name);
        }
    }

    thread->entry(thread->argument);

    return 0;
}

nethernet_status nethernet_thread_os_start(nethernet_thread *thread)
{
    const uintptr_t handle = _beginthreadex(NULL, 0, thread_win_trampoline, thread, 0, NULL);

    if (handle == 0) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    thread->native_handle = (uint64_t)handle;

    return NETHERNET_STATUS_OK;
}

void nethernet_thread_os_join(nethernet_thread *thread)
{
    const HANDLE handle = (HANDLE)thread->native_handle;
    WaitForSingleObject(handle, INFINITE);
    CloseHandle(handle);
}

uint64_t nethernet_thread_os_current_id(void)
{
    return GetCurrentThreadId();
}

void nethernet_thread_os_sleep_ms(const uint32_t milliseconds)
{
    Sleep(milliseconds);
}
