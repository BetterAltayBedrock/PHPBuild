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
 * @file system_trust_anchors.h
 * @brief Certificate authorities trusted by the operating system.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
