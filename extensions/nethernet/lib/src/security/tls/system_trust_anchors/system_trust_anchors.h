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
 * @file system_trust_anchors.h
 * @brief Certificate authorities trusted by the operating system.
 */

#ifndef NETHERNET_SECURITY_TLS_SYSTEM_TRUST_ANCHORS_SYSTEM_TRUST_ANCHORS_H
#define NETHERNET_SECURITY_TLS_SYSTEM_TRUST_ANCHORS_SYSTEM_TRUST_ANCHORS_H

#include <mbedtls/x509_crt.h>

#include "nethernet/allocator.h"
#include "nethernet/status.h"

/**
 * @brief Appends the authorities the system trusts for TLS servers to a chain.
 *
 * On Linux the bundle named by SSL_CERT_FILE is read, otherwise the first bundle found at the usual distribution
 * paths. On Windows the "ROOT" store of the system is read. Certificates Mbed TLS cannot parse are skipped.
 *
 * @param allocator Provider of the temporary file buffer.
 * @param chain     Initialized chain that receives the certificates.
 * @return NETHERNET_STATUS_OK with at least one certificate, NETHERNET_STATUS_OUT_OF_MEMORY, or
 *         NETHERNET_STATUS_SYSTEM_FAILURE when the system offers none.
 */
nethernet_status nethernet_system_trust_anchors_load(const nethernet_allocator *allocator, mbedtls_x509_crt *chain);

#endif /* NETHERNET_SECURITY_TLS_SYSTEM_TRUST_ANCHORS_SYSTEM_TRUST_ANCHORS_H */
