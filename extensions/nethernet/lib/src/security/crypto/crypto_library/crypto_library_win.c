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
 * @file crypto_library_win.c
 * @brief Windows variant of the crypto library start-up: SRW locks and condition variables for PSA.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include <windows.h>

#include <mbedtls/threading.h>

#include "security/crypto/crypto_library/crypto_library_os.h"

static int crypto_library_win_mutex_init(mbedtls_platform_mutex_t *mutex)
{
    InitializeSRWLock(mutex);

    return 0;
}

static void crypto_library_win_mutex_destroy(mbedtls_platform_mutex_t *mutex)
{
    (void)mutex;
}

static int crypto_library_win_mutex_lock(mbedtls_platform_mutex_t *mutex)
{
    AcquireSRWLockExclusive(mutex);

    return 0;
}

static int crypto_library_win_mutex_unlock(mbedtls_platform_mutex_t *mutex)
{
    ReleaseSRWLockExclusive(mutex);

    return 0;
}

static int crypto_library_win_condition_init(mbedtls_platform_condition_variable_t *condition)
{
    InitializeConditionVariable(condition);

    return 0;
}

static void crypto_library_win_condition_destroy(mbedtls_platform_condition_variable_t *condition)
{
    (void)condition;
}

static int crypto_library_win_condition_signal(mbedtls_platform_condition_variable_t *condition)
{
    WakeConditionVariable(condition);

    return 0;
}

static int crypto_library_win_condition_broadcast(mbedtls_platform_condition_variable_t *condition)
{
    WakeAllConditionVariable(condition);

    return 0;
}

static int crypto_library_win_condition_wait(mbedtls_platform_condition_variable_t *condition,
                                             mbedtls_platform_mutex_t *mutex)
{
    return SleepConditionVariableSRW(condition, mutex, INFINITE, 0) ? 0 : MBEDTLS_ERR_THREADING_USAGE_ERROR;
}

static BOOL CALLBACK crypto_library_win_install(const PINIT_ONCE once, const PVOID parameter, PVOID *context)
{
    (void)once;
    (void)parameter;
    (void)context;
    mbedtls_threading_set_alt(
        crypto_library_win_mutex_init, crypto_library_win_mutex_destroy, crypto_library_win_mutex_lock,
        crypto_library_win_mutex_unlock, crypto_library_win_condition_init, crypto_library_win_condition_destroy,
        crypto_library_win_condition_signal, crypto_library_win_condition_broadcast, crypto_library_win_condition_wait);

    return TRUE;
}

nethernet_status nethernet_crypto_library_os_prepare_threading(void)
{
    /* The one-time guard is the only process-wide state; it is set once and never changes again. */
    static INIT_ONCE installed = INIT_ONCE_STATIC_INIT;

    return InitOnceExecuteOnce(&installed, crypto_library_win_install, NULL, NULL) ? NETHERNET_STATUS_OK
                                                                                   : NETHERNET_STATUS_SYSTEM_FAILURE;
}
