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
 * @file system_trust_anchors_win.c
 * @brief Trusted certificate authorities from the "ROOT" store of the system.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <wincrypt.h>

#include "security/tls/system_trust_anchors/system_trust_anchors_os.h"

/* Name of the system store that holds the trusted root authorities. */
#define ANCHORS_STORE_ROOT L"ROOT"

nethernet_status nethernet_system_trust_anchors_os_load(const nethernet_allocator *allocator, mbedtls_x509_crt *chain)
{
    (void)allocator;
    const HCERTSTORE store = CertOpenSystemStoreW(0, ANCHORS_STORE_ROOT);

    if (store == NULL) {
        return NETHERNET_STATUS_SYSTEM_FAILURE;
    }

    for (PCCERT_CONTEXT context = CertEnumCertificatesInStore(store, NULL); context != NULL;
         context = CertEnumCertificatesInStore(store, context)) {
        if (context->dwCertEncodingType == X509_ASN_ENCODING) {
            (void)mbedtls_x509_crt_parse_der(chain, context->pbCertEncoded, context->cbCertEncoded);
        }
    }

    CertCloseStore(store, 0);

    return NETHERNET_STATUS_OK;
}
