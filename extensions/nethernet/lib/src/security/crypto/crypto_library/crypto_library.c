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
 * @file crypto_library.c
 * @brief Process-wide start-up of the PSA crypto library.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/crypto_library/crypto_library.h"

#include <psa/crypto.h>

#include "security/crypto/crypto_library/crypto_library_os.h"

nethernet_status nethernet_crypto_library_acquire(void)
{
    const nethernet_status status = nethernet_crypto_library_os_prepare_threading();

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    /* psa_crypto_init() is idempotent and serialized internally once threading is installed. */

    return psa_crypto_init() == PSA_SUCCESS ? NETHERNET_STATUS_OK : NETHERNET_STATUS_CRYPTO_FAILURE;
}
