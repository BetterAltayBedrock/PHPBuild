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
 * @file event_loop_win.c
 * @brief Windows variant of the event loop, built on an I/O completion port.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "platform/net/event_loop/event_loop_win.h"

#include <winternl.h>

#include <stdalign.h>
#include <stdbool.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_os.h"

#define EVENT_LOOP_WIN_BATCH     256
#define EVENT_LOOP_WIN_DRAIN_MS  5000u /**< Longest wait for cancelled operations when a loop is destroyed. */
#define EVENT_LOOP_WIN_TICK_MS   16u   /**< Granularity of an ordinary timed wait; the guard of a precise one. */
#define EVENT_LOOP_WIN_TIMER_KEY 1u    /**< Completion key of the precise timer; wake-ups use zero. */

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#  define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002u
#endif

#define EVENT_LOOP_WIN_NTDLL              L"ntdll.dll"
#define EVENT_LOOP_WIN_NT_CREATE_PACKET   "NtCreateWaitCompletionPacket"
#define EVENT_LOOP_WIN_NT_ASSOCIATE       "NtAssociateWaitCompletionPacket"
#define EVENT_LOOP_WIN_NT_CANCEL          "NtCancelWaitCompletionPacket"
#define EVENT_LOOP_WIN_PACKET_ACCESS      0x001F0003u /**< All access to a wait completion packet. */
#define EVENT_LOOP_WIN_NT_STATUS_PENDING  ((NTSTATUS)0x00000103L)
#define EVENT_LOOP_WIN_NT_STATUS_CANCELED ((NTSTATUS)0xC0000120L)

/* NTSTATUS values reported in OVERLAPPED.Internal. */
#define EVENT_LOOP_WIN_STATUS_SUCCESS                 0x00000000u
#define EVENT_LOOP_WIN_STATUS_BUFFER_OVERFLOW         0x80000005u
#define EVENT_LOOP_WIN_STATUS_IO_TIMEOUT              0xC00000B5u
#define EVENT_LOOP_WIN_STATUS_CANCELLED               0xC0000120u
#define EVENT_LOOP_WIN_STATUS_LOCAL_DISCONNECT        0xC000013Bu
#define EVENT_LOOP_WIN_STATUS_REMOTE_DISCONNECT       0xC000013Cu
#define EVENT_LOOP_WIN_STATUS_CONNECTION_DISCONNECTED 0xC000020Cu
#define EVENT_LOOP_WIN_STATUS_CONNECTION_RESET        0xC000020Du
#define EVENT_LOOP_WIN_STATUS_CONNECTION_REFUSED      0xC0000236u
#define EVENT_LOOP_WIN_STATUS_NETWORK_UNREACHABLE     0xC000023Cu
#define EVENT_LOOP_WIN_STATUS_HOST_UNREACHABLE        0xC000023Du
#define EVENT_LOOP_WIN_STATUS_PROTOCOL_UNREACHABLE    0xC000023Eu
#define EVENT_LOOP_WIN_STATUS_PORT_UNREACHABLE        0xC000023Fu
#define EVENT_LOOP_WIN_STATUS_CONNECTION_ABORTED      0xC0000241u

typedef NTSTATUS(NTAPI *event_loop_win_create_packet_function)(PHANDLE packet, ACCESS_MASK access,
                                                               POBJECT_ATTRIBUTES attributes);
typedef NTSTATUS(NTAPI *event_loop_win_associate_function)(HANDLE packet, HANDLE port, HANDLE target, PVOID key,
                                                           PVOID apc_context, NTSTATUS status, ULONG_PTR information,
                                                           PBOOLEAN already_signaled);
typedef NTSTATUS(NTAPI *event_loop_win_cancel_function)(HANDLE packet, BOOLEAN remove_signaled);

/**
 * A timed wait on the port ends on the system tick, about 15.6 ms. A high resolution timer (Windows 10 1803 and later)
 * fires within a millisecond; a wait completion packet (Windows 8 and later) turns its expiry into a completion on
 * the port. Together they keep tick schedules and short timers on time without changing the timer resolution of the
 * whole process. Where either is missing, waits keep the tick.
 */
typedef struct event_loop_win_timer {
    HANDLE timer;                                /**< High resolution timer. */
    HANDLE packet;                               /**< Queues a completion on the port when the timer fires. */
    event_loop_win_associate_function associate; /**< NtAssociateWaitCompletionPacket. */
    event_loop_win_cancel_function cancel;       /**< NtCancelWaitCompletionPacket. */
    bool associated;                             /**< The packet waits on the timer or sits on the port. */
} event_loop_win_timer;

struct nethernet_event_loop_os {
    HANDLE port;
    event_loop_win_timer precise; /**< Ends timed waits on time; its handles are NULL where Windows has none. */
    uint32_t outstanding;         /**< Overlapped operations whose completion has not been dispatched. */
    OVERLAPPED_ENTRY entries[EVENT_LOOP_WIN_BATCH];
};

static nethernet_status event_loop_win_status_from_ntstatus(const ULONG_PTR raw)
{
    switch ((uint32_t)raw) {
    case EVENT_LOOP_WIN_STATUS_SUCCESS:
        return NETHERNET_STATUS_OK;
    case EVENT_LOOP_WIN_STATUS_CANCELLED:
        return NETHERNET_STATUS_CLOSED;
    case EVENT_LOOP_WIN_STATUS_BUFFER_OVERFLOW:
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    case EVENT_LOOP_WIN_STATUS_IO_TIMEOUT:
        return NETHERNET_STATUS_TIMED_OUT;
    case EVENT_LOOP_WIN_STATUS_CONNECTION_REFUSED:
        return NETHERNET_STATUS_CONNECTION_REFUSED;
    case EVENT_LOOP_WIN_STATUS_LOCAL_DISCONNECT:
    case EVENT_LOOP_WIN_STATUS_REMOTE_DISCONNECT:
    case EVENT_LOOP_WIN_STATUS_CONNECTION_DISCONNECTED:
    case EVENT_LOOP_WIN_STATUS_CONNECTION_RESET:
    case EVENT_LOOP_WIN_STATUS_CONNECTION_ABORTED:
        return NETHERNET_STATUS_CONNECTION_RESET;
    case EVENT_LOOP_WIN_STATUS_NETWORK_UNREACHABLE:
    case EVENT_LOOP_WIN_STATUS_HOST_UNREACHABLE:
    case EVENT_LOOP_WIN_STATUS_PROTOCOL_UNREACHABLE:
    case EVENT_LOOP_WIN_STATUS_PORT_UNREACHABLE:
        return NETHERNET_STATUS_UNREACHABLE;
    default:
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }
}

nethernet_status nethernet_event_loop_win_status_from_error(const int error)
{
    switch (error) {
    case WSAEWOULDBLOCK:
        return NETHERNET_STATUS_WOULD_BLOCK;
    case WSAEMSGSIZE:
        return NETHERNET_STATUS_MESSAGE_TOO_LARGE;
    case WSAEADDRINUSE:
    case WSAEACCES:
        return NETHERNET_STATUS_ADDRESS_IN_USE;
    case WSAECONNREFUSED:
        return NETHERNET_STATUS_CONNECTION_REFUSED;
    case WSAECONNRESET:
    case WSAECONNABORTED:
    case WSAENETRESET:
        return NETHERNET_STATUS_CONNECTION_RESET;
    case WSAENETUNREACH:
    case WSAEHOSTUNREACH:
        return NETHERNET_STATUS_UNREACHABLE;
    case WSAETIMEDOUT:
        return NETHERNET_STATUS_TIMED_OUT;
    case WSAEINVAL:
    case WSAEAFNOSUPPORT:
    case WSAEADDRNOTAVAIL:
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    case WSAENOBUFS:
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    default:
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }
}

static void event_loop_win_timer_close(event_loop_win_timer *precise)
{
    if (precise->packet != NULL) {
        if (precise->associated) {
            (void)precise->cancel(precise->packet, TRUE);
        }

        CloseHandle(precise->packet);
    }

    if (precise->timer != NULL) {
        CloseHandle(precise->timer);
    }

    *precise = (event_loop_win_timer){0};
}

static void event_loop_win_timer_create(event_loop_win_timer *precise)
{
    const HMODULE ntdll = GetModuleHandleW(EVENT_LOOP_WIN_NTDLL);
    const FARPROC create = ntdll != NULL ? GetProcAddress(ntdll, EVENT_LOOP_WIN_NT_CREATE_PACKET) : NULL;
    const FARPROC associate = ntdll != NULL ? GetProcAddress(ntdll, EVENT_LOOP_WIN_NT_ASSOCIATE) : NULL;
    const FARPROC cancel = ntdll != NULL ? GetProcAddress(ntdll, EVENT_LOOP_WIN_NT_CANCEL) : NULL;
    event_loop_win_create_packet_function create_packet = NULL;

    *precise = (event_loop_win_timer){0};

    if (create == NULL || associate == NULL || cancel == NULL) {
        return;
    }

    /* Function pointers of different types are converted through their bytes, which C allows and casts do not. */
    memcpy(&create_packet, &create, sizeof(create_packet));
    memcpy(&precise->associate, &associate, sizeof(precise->associate));
    memcpy(&precise->cancel, &cancel, sizeof(precise->cancel));
    precise->timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);

    if (precise->timer == NULL || create_packet(&precise->packet, EVENT_LOOP_WIN_PACKET_ACCESS, NULL) < 0) {
        precise->packet = NULL;
        event_loop_win_timer_close(precise);
    }
}

nethernet_status nethernet_event_loop_os_create(nethernet_event_loop *loop)
{
    nethernet_event_loop_os *os = nethernet_allocate_zeroed(&loop->allocator, sizeof(*os),
                                                            alignof(nethernet_event_loop_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);

    if (os->port == NULL) {
        nethernet_release(&loop->allocator, os, sizeof(*os));

        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    event_loop_win_timer_create(&os->precise);
    loop->os = os;

    return NETHERNET_STATUS_OK;
}

void nethernet_event_loop_os_drain(nethernet_event_loop *loop)
{
    const ULONGLONG deadline = GetTickCount64() + EVENT_LOOP_WIN_DRAIN_MS;

    while (loop->os->outstanding > 0 && GetTickCount64() < deadline) {
        (void)nethernet_event_loop_os_wait(loop, 50);
    }
}

void nethernet_event_loop_os_destroy(nethernet_event_loop *loop)
{
    nethernet_event_loop_os *os = loop->os;

    event_loop_win_timer_close(&os->precise);
    CloseHandle(os->port);
    nethernet_release(&loop->allocator, os, sizeof(*os));
    loop->os = NULL;
}

/* Arms the precise timer for a timed wait that blocks; false leaves the wait to the tick. */
static bool event_loop_win_timer_arm(event_loop_win_timer *precise, HANDLE port, const uint32_t timeout_ms)
{
    /* The guard added to the timeout must not reach INFINITE. */
    if (precise->packet == NULL || timeout_ms == 0 || timeout_ms >= INFINITE - EVENT_LOOP_WIN_TICK_MS) {
        return false;
    }

    if (precise->associated) {
        /* Removes a packet that fired after its wait ended. PENDING: it is being queued now and will end this wait. */
        const NTSTATUS cancelled = precise->cancel(precise->packet, TRUE);

        if (cancelled == EVENT_LOOP_WIN_NT_STATUS_PENDING ||
            (cancelled < 0 && cancelled != EVENT_LOOP_WIN_NT_STATUS_CANCELED)) {
            return false;
        }

        precise->associated = false;
    }

    /* Negative: relative, in units of 100 ns. */
    const LARGE_INTEGER due = {.QuadPart = -((LONGLONG)timeout_ms * 10000)};

    if (!SetWaitableTimer(precise->timer, &due, 0, NULL, NULL, FALSE)) {
        return false;
    }

    BOOLEAN signaled = FALSE;

    if (precise->associate(precise->packet, port, precise->timer, (PVOID)(ULONG_PTR)EVENT_LOOP_WIN_TIMER_KEY, NULL, 0,
                           0, &signaled) < 0) {
        return false;
    }

    precise->associated = true;

    return true;
}

nethernet_status nethernet_event_loop_os_wait(nethernet_event_loop *loop, const uint32_t timeout_ms)
{
    nethernet_event_loop_os *os = loop->os;
    ULONG count = 0;
    DWORD timeout = timeout_ms == NETHERNET_EVENT_LOOP_WAIT_FOREVER ? INFINITE : (DWORD)timeout_ms;

    /* The timer ends a precise wait; the timeout is only a guard should its completion never come. */
    if (event_loop_win_timer_arm(&os->precise, os->port, timeout_ms)) {
        timeout += EVENT_LOOP_WIN_TICK_MS;
    }

    if (!GetQueuedCompletionStatusEx(os->port, os->entries, EVENT_LOOP_WIN_BATCH, &count, timeout, FALSE)) {
        return GetLastError() == WAIT_TIMEOUT ? NETHERNET_STATUS_OK : NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    for (ULONG index = 0; index < count; index++) {
        OVERLAPPED *overlapped = os->entries[index].lpOverlapped;

        /* Wake-ups and the precise timer complete without an OVERLAPPED. */
        if (overlapped == NULL) {
            if (os->entries[index].lpCompletionKey == EVENT_LOOP_WIN_TIMER_KEY) {
                os->precise.associated = false;
            }

            continue;
        }

        nethernet_completion *completion = (nethernet_completion *)overlapped;
        os->outstanding--;
        const nethernet_status status = event_loop_win_status_from_ntstatus(overlapped->Internal);
        completion->on_complete(completion, os->entries[index].dwNumberOfBytesTransferred, status);
    }

    return NETHERNET_STATUS_OK;
}

void nethernet_event_loop_os_wake(nethernet_event_loop *loop)
{
    PostQueuedCompletionStatus(loop->os->port, 0, 0, NULL);
}

nethernet_status nethernet_event_loop_win_attach(nethernet_event_loop *loop, const SOCKET socket)
{
    if (CreateIoCompletionPort((HANDLE)socket, loop->os->port, 0, 0) != loop->os->port) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    SetFileCompletionNotificationModes((HANDLE)socket, FILE_SKIP_SET_EVENT_ON_HANDLE);

    return NETHERNET_STATUS_OK;
}

void nethernet_event_loop_win_issued(nethernet_event_loop *loop)
{
    loop->os->outstanding++;
}

void nethernet_completion_reset(nethernet_completion *completion)
{
    memset(&completion->overlapped, 0, sizeof(completion->overlapped));
}
