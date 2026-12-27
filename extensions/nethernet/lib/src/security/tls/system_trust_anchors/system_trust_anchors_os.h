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
 * @file system_trust_anchors_os.h
 * @brief Platform source of the trusted certificate authorities.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
