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
 * @file system_trust_anchors_win.c
 * @brief Trusted certificate authorities from the "ROOT" store of the system.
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
