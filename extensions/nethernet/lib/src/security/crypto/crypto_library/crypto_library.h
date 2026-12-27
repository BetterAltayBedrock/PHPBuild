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
 * @file crypto_library.h
 * @brief Process-wide start-up of the PSA crypto library shared by every runtime and worker.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_H
#define NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_H

#include "nethernet/status.h"

/**
 * @brief Initializes the crypto library on first use; later calls only confirm it is ready.
 *
 * The library stays initialized for the rest of the process, because other runtimes may share it.
 *
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 * @note Thread-safe.
 */
nethernet_status nethernet_crypto_library_acquire(void);

#endif /* NETHERNET_SECURITY_CRYPTO_CRYPTO_LIBRARY_CRYPTO_LIBRARY_H */
