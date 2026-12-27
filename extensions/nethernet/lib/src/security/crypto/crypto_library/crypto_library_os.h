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
 * @file crypto_library_os.h
 * @brief Function each platform variant of the crypto library start-up provides.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_OS_H
#define NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_OS_H

#include "nethernet/status.h"

/**
 * @brief Installs the threading primitives the crypto library needs, exactly once per process.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_SYSTEM_FAILURE.
 * @note Thread-safe.
 */
nethernet_status nethernet_crypto_library_os_prepare_threading(void);

#endif /* NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_OS_H */
