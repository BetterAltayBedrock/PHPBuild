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
 * @file system_trust_anchors.c
 * @brief Certificate authorities trusted by the operating system.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/tls/system_trust_anchors/system_trust_anchors.h"

#include "security/tls/system_trust_anchors/system_trust_anchors_os.h"

nethernet_status nethernet_system_trust_anchors_load(const nethernet_allocator *allocator, mbedtls_x509_crt *chain)
{
    const nethernet_status status = nethernet_system_trust_anchors_os_load(allocator, chain);

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    return chain->raw.len > 0 ? NETHERNET_STATUS_OK : NETHERNET_STATUS_SYSTEM_FAILURE;
}
