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
 * @file system_trust_anchors_os.h
 * @brief Platform source of the trusted certificate authorities.
 */

#ifndef NETHERNET_SECURITY_TLS_SYSTEM_TRUST_ANCHORS_SYSTEM_TRUST_ANCHORS_OS_H
#define NETHERNET_SECURITY_TLS_SYSTEM_TRUST_ANCHORS_SYSTEM_TRUST_ANCHORS_OS_H

#include <mbedtls/x509_crt.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/**
 * @brief Appends the certificates of the system store to a chain.
 *
 * @param allocator Provider of temporary buffers.
 * @param chain     Chain to extend.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_OUT_OF_MEMORY or NETHERNET_STATUS_SYSTEM_FAILURE.
 */
nethernet_status nethernet_system_trust_anchors_os_load(const nethernet_allocator *allocator, mbedtls_x509_crt *chain);

#endif /* NETHERNET_SECURITY_TLS_SYSTEM_TRUST_ANCHORS_SYSTEM_TRUST_ANCHORS_OS_H */
