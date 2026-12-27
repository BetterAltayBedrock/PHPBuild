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
 * @file threading_alt.h
 * @brief Windows threading primitives handed to TF-PSA-Crypto when MBEDTLS_THREADING_ALT is set.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_THREADING_ALT_H
#define NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_THREADING_ALT_H

/* winsock2.h first: Mbed TLS includes it later and it must precede windows.h. */
#include <winsock2.h>
#include <windows.h>

/** @brief Mutex type used by TF-PSA-Crypto on Windows. */
typedef SRWLOCK mbedtls_platform_mutex_t;

/** @brief Condition variable type used by TF-PSA-Crypto on Windows. */
typedef CONDITION_VARIABLE mbedtls_platform_condition_variable_t;

#endif /* NETHERNET_SECURITY_CRYPTO_MBEDTLS_CONFIG_THREADING_ALT_H */
