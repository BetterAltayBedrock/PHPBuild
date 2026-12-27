/*
 * PHPBuild - PHP binaries and extensions for BetterAltay
 * https://github.com/BetterAltayBedrock/PHPBuild
 *
 * Developed and maintained by the BetterAltay contributors.
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the LICENSE file for the full license text.
 */

/**
 * @file system_trust_anchors.c
 * @brief Certificate authorities trusted by the operating system.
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
