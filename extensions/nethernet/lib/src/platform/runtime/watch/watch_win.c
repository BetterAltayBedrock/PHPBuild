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
 * @file watch_win.c
 * @brief Watches on Windows: AFD poll requests on the base socket, completed on the I/O completion port of the loop.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <winsock2.h>
#include <windows.h>
#include <winternl.h>
#include <mswsock.h>

#include <stdalign.h>
#include <string.h>

#include "core/memory/allocation.h"
#include "platform/net/event_loop/event_loop_win.h"
#include "platform/runtime/watch/watch_os.h"

#define WATCH_AFD_DEVICE         L"\\Device\\Afd\\Nethernet"
#define WATCH_NTDLL              L"ntdll.dll"
#define WATCH_NT_CREATE_FILE     "NtCreateFile"
#define WATCH_NT_DEVICE_CONTROL  "NtDeviceIoControlFile"
#define WATCH_IOCTL_AFD_POLL     0x00012024u
#define WATCH_STATUS_PENDING     0x00000103L
#define WATCH_FILE_OPEN          0x00000001u
#define WATCH_SIO_BASE_HANDLE    0x48000022u
#define WATCH_SIO_BSP_HANDLE     0x4800001Bu
#define WATCH_SIO_BSP_SELECT     0x4800001Cu
#define WATCH_SIO_BSP_POLL       0x4800001Du
#define WATCH_AFD_RECEIVE        0x0001u
#define WATCH_AFD_RECEIVE_URGENT 0x0002u
#define WATCH_AFD_SEND           0x0004u
#define WATCH_AFD_DISCONNECT     0x0008u
#define WATCH_AFD_ABORT          0x0010u
#define WATCH_AFD_LOCAL_CLOSE    0x0020u
#define WATCH_AFD_ACCEPT         0x0080u
#define WATCH_AFD_CONNECT_FAIL   0x0100u
#define WATCH_AFD_READ_EVENTS                                                                                          \
    (WATCH_AFD_RECEIVE | WATCH_AFD_RECEIVE_URGENT | WATCH_AFD_ACCEPT | WATCH_AFD_DISCONNECT | WATCH_AFD_ABORT |        \
     WATCH_AFD_LOCAL_CLOSE | WATCH_AFD_CONNECT_FAIL)
#define WATCH_AFD_WRITE_EVENTS (WATCH_AFD_SEND | WATCH_AFD_ABORT | WATCH_AFD_LOCAL_CLOSE | WATCH_AFD_CONNECT_FAIL)

typedef NTSTATUS(NTAPI *watch_create_file_function)(PHANDLE handle, ACCESS_MASK access, POBJECT_ATTRIBUTES attributes,
                                                    PIO_STATUS_BLOCK status, PLARGE_INTEGER size, ULONG file_attributes,
                                                    ULONG share, ULONG disposition, ULONG options, PVOID buffer,
                                                    ULONG length);
typedef NTSTATUS(NTAPI *watch_device_control_function)(HANDLE handle, HANDLE event, PVOID apc_routine,
                                                       PVOID apc_context, PIO_STATUS_BLOCK status, ULONG code,
                                                       PVOID input, ULONG input_size, PVOID output, ULONG output_size);

/** One socket and the events an AFD poll waits for, as the driver reads them. */
typedef struct watch_afd_handle {
    HANDLE handle;   /**< Base socket. */
    ULONG events;    /**< Requested, then reported, AFD_POLL_* events. */
    NTSTATUS status; /**< Result for this socket. */
} watch_afd_handle;

/** Request and result of IOCTL_AFD_POLL for one socket. */
typedef struct watch_afd_poll {
    LARGE_INTEGER timeout;       /**< Never: INT64_MAX. */
    ULONG count;                 /**< Number of sockets: one. */
    ULONG exclusive;             /**< FALSE. */
    watch_afd_handle sockets[1]; /**< The socket. */
} watch_afd_poll;

struct nethernet_watch_host {
    HANDLE afd;                            /**< Helper handle of the AFD driver, on the completion port. */
    watch_device_control_function control; /**< NtDeviceIoControlFile. */
};

struct nethernet_watch_os {
    nethernet_completion completion; /**< Completion of the pending poll; first member. */
    nethernet_watch *watch;          /**< Owner. */
    watch_afd_poll poll;             /**< Request and result. */
    HANDLE base;                     /**< Base socket of the watched handle. */
    bool pending;                    /**< A poll is in flight. */
    bool closing;                    /**< Destroyed while a poll was in flight or its function ran. */
    bool reporting;                  /**< The function of the watch is running. */
};

static void watch_win_complete(nethernet_completion *completion, DWORD bytes, nethernet_status status);

static void watch_win_free(nethernet_watch *watch)
{
    const nethernet_allocator *const allocator = watch->allocator;

    nethernet_release(allocator, watch->os, sizeof(*watch->os));
    nethernet_release(allocator, watch, sizeof(*watch));
}

static bool watch_win_resolve(watch_create_file_function *out_create, watch_device_control_function *out_control)
{
    const HMODULE ntdll = GetModuleHandleW(WATCH_NTDLL);
    const FARPROC create = ntdll != NULL ? GetProcAddress(ntdll, WATCH_NT_CREATE_FILE) : NULL;
    const FARPROC control = ntdll != NULL ? GetProcAddress(ntdll, WATCH_NT_DEVICE_CONTROL) : NULL;

    if (create == NULL || control == NULL) {
        return false;
    }

    /* Function pointers of different types are converted through their bytes, which C allows and casts do not. */
    memcpy(out_create, &create, sizeof(*out_create));
    memcpy(out_control, &control, sizeof(*out_control));

    return true;
}

static nethernet_status watch_win_host(nethernet_watch *watch, nethernet_watch_host **out_host)
{
    if (*watch->host != NULL) {
        *out_host = *watch->host;

        return NETHERNET_STATUS_OK;
    }

    watch_create_file_function create = NULL;
    watch_device_control_function control = NULL;

    if (!watch_win_resolve(&create, &control)) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    nethernet_watch_host *const host = nethernet_allocate_zeroed(watch->allocator, sizeof(*host),
                                                                 alignof(nethernet_watch_host));

    if (host == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    UNICODE_STRING name = {
        .Length = (USHORT)(sizeof(WATCH_AFD_DEVICE) - sizeof(WCHAR)),
        .MaximumLength = (USHORT)sizeof(WATCH_AFD_DEVICE),
        .Buffer = (PWSTR)WATCH_AFD_DEVICE,
    };
    OBJECT_ATTRIBUTES attributes = {.Length = sizeof(OBJECT_ATTRIBUTES), .ObjectName = &name};
    IO_STATUS_BLOCK io;
    HANDLE afd = NULL;
    const NTSTATUS opened = create(&afd, SYNCHRONIZE, &attributes, &io, NULL, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   WATCH_FILE_OPEN, 0, NULL, 0);

    if (opened != 0 ||
        nethernet_event_loop_win_attach(nethernet_worker_loop(watch->worker), (SOCKET)afd) != NETHERNET_STATUS_OK) {
        if (opened == 0) {
            CloseHandle(afd);
        }

        nethernet_release(watch->allocator, host, sizeof(*host));

        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    host->afd = afd;
    host->control = control;
    *watch->host = host;
    *out_host = host;

    return NETHERNET_STATUS_OK;
}

/* Layered providers may wrap the socket; the poll has to name the socket of the base provider. */
static HANDLE watch_win_base(const SOCKET socket)
{
    static const DWORD codes[] = {
        WATCH_SIO_BASE_HANDLE,
        WATCH_SIO_BSP_POLL,
        WATCH_SIO_BSP_SELECT,
        WATCH_SIO_BSP_HANDLE,
    };

    for (size_t index = 0; index < sizeof(codes) / sizeof(codes[0]); index++) {
        SOCKET base = INVALID_SOCKET;
        DWORD bytes = 0;

        if (WSAIoctl(socket, codes[index], NULL, 0, &base, sizeof(base), &bytes, NULL, NULL) == 0 &&
            base != INVALID_SOCKET) {
            return (HANDLE)base;
        }
    }

    return NULL;
}

nethernet_status nethernet_watch_os_open(nethernet_watch *watch)
{
    nethernet_watch_host *host = NULL;
    const HANDLE base = watch_win_base((SOCKET)watch->handle);

    if (base == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    const nethernet_status status = watch_win_host(watch, &host);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    nethernet_watch_os *const os = nethernet_allocate_zeroed(watch->allocator, sizeof(*os),
                                                             alignof(nethernet_watch_os));

    if (os == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    os->base = base;
    os->watch = watch;
    os->completion.on_complete = watch_win_complete;
    watch->os = os;

    return NETHERNET_STATUS_OK;
}

static ULONG watch_win_afd_events(const uint32_t interest)
{
    ULONG events = 0;

    if ((interest & NETHERNET_WATCH_READABLE) != 0) {
        events |= WATCH_AFD_READ_EVENTS;
    }

    if ((interest & NETHERNET_WATCH_WRITABLE) != 0) {
        events |= WATCH_AFD_WRITE_EVENTS;
    }

    return events;
}

static nethernet_status watch_win_issue(nethernet_watch *watch)
{
    nethernet_watch_os *const os = watch->os;
    const nethernet_watch_host *const host = *watch->host;
    const ULONG size = (ULONG)sizeof(os->poll);

    nethernet_completion_reset(&os->completion);
    os->poll = (watch_afd_poll){
        .timeout = {.QuadPart = INT64_MAX},
        .count = 1,
        .exclusive = FALSE,
        .sockets = {{.handle = os->base, .events = watch_win_afd_events(watch->interest), .status = 0}},
    };

    /* The status block shares the layout of the first members of OVERLAPPED, so the port reports this record. */
    const NTSTATUS status =
        host->control(host->afd, NULL, NULL, &os->completion.overlapped, (PIO_STATUS_BLOCK)&os->completion.overlapped,
                      WATCH_IOCTL_AFD_POLL, &os->poll, size, &os->poll, size);

    if (status != 0 && status != WATCH_STATUS_PENDING) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    os->pending = true;
    nethernet_event_loop_win_issued(nethernet_worker_loop(watch->worker));

    return NETHERNET_STATUS_OK;
}

static void watch_win_cancel(const nethernet_watch *watch)
{
    const nethernet_watch_host *const host = *watch->host;

    (void)CancelIoEx(host->afd, &watch->os->completion.overlapped);
}

static uint32_t watch_win_ready(const watch_afd_poll *poll)
{
    const ULONG events = poll->count > 0 ? poll->sockets[0].events : 0;
    uint32_t ready = 0;

    if ((events & WATCH_AFD_READ_EVENTS) != 0) {
        ready |= NETHERNET_WATCH_READABLE;
    }

    if ((events & WATCH_AFD_WRITE_EVENTS) != 0) {
        ready |= NETHERNET_WATCH_WRITABLE;
    }

    return ready;
}

static void watch_win_complete(nethernet_completion *completion, DWORD bytes, const nethernet_status status)
{
    nethernet_watch_os *const os = (nethernet_watch_os *)completion;
    nethernet_watch *const watch = os->watch;

    (void)bytes;
    os->pending = false;

    if (os->closing) {
        watch_win_free(watch);

        return;
    }

    /* A cancelled poll only makes room for one with the new interest. */
    if (status != NETHERNET_STATUS_CLOSED) {
        os->reporting = true;
        nethernet_watch_report(watch,
                               status == NETHERNET_STATUS_OK ? watch_win_ready(&os->poll)
                                                             : (NETHERNET_WATCH_READABLE | NETHERNET_WATCH_WRITABLE));
        os->reporting = false;

        if (os->closing) {
            watch_win_free(watch);

            return;
        }
    }

    /* A failed poll is reported as readiness; the application finds the error on the socket and stops watching. */
    if (watch->interest != 0 && (status == NETHERNET_STATUS_OK || status == NETHERNET_STATUS_CLOSED)) {
        (void)watch_win_issue(watch);
    }
}

nethernet_status nethernet_watch_os_apply(nethernet_watch *watch)
{
    nethernet_watch_os *const os = watch->os;

    if (os->pending) {
        watch_win_cancel(watch);

        return NETHERNET_STATUS_OK;
    }

    if (watch->interest == 0 || os->reporting) {
        return NETHERNET_STATUS_OK;
    }

    return watch_win_issue(watch);
}

void nethernet_watch_os_close(nethernet_watch *watch)
{
    nethernet_watch_os *const os = watch->os;

    if (os->pending) {
        os->closing = true;
        watch_win_cancel(watch);

        return;
    }

    if (os->reporting) {
        os->closing = true;

        return;
    }

    watch_win_free(watch);
}

void nethernet_watch_host_destroy(nethernet_watch_host *host, const nethernet_allocator *allocator)
{
    if (host == NULL) {
        return;
    }

    CloseHandle(host->afd);
    nethernet_release(allocator, host, sizeof(*host));
}
