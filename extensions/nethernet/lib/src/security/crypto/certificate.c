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
 * @file certificate.c
 * @brief Self-signed ECDSA P-256 certificate that authenticates the DTLS side of a session.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#include "security/crypto/certificate.h"

#include <stdalign.h>
#include <string.h>

#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>

#include "core/memory/allocation.h"
#include "security/crypto/random.h"

/* A P-256 certificate with the fields below encodes to well under this size. */
#define CERTIFICATE_DER_CAPACITY 1024u

/* Validity of the self-signed certificate; DTLS peers check its fingerprint, not its dates. */
#define CERTIFICATE_VALUE_NOT_BEFORE "20250101000000"
#define CERTIFICATE_VALUE_NOT_AFTER  "20450101000000"

#define CERTIFICATE_SERIAL_SIZE 16u

#define CERTIFICATE_VALUE_CN_NETHERNET "CN=nethernet"

struct nethernet_certificate {
    nethernet_allocator allocator;
    mbedtls_svc_key_id_t key;
    size_t der_size;
    uint8_t der[CERTIFICATE_DER_CAPACITY];
    uint8_t fingerprint[NETHERNET_SHA256_SIZE];
};

static nethernet_status certificate_generate_key(mbedtls_svc_key_id_t *out_key)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, 256);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_HASH | PSA_KEY_USAGE_SIGN_MESSAGE);
    /* The algorithm the TLS layer signs with: deterministic ECDSA whenever Mbed TLS provides it. */
    psa_set_key_algorithm(&attributes, MBEDTLS_PK_ALG_ECDSA(PSA_ALG_ANY_HASH));

    return psa_generate_key(&attributes, out_key) == PSA_SUCCESS ? NETHERNET_STATUS_OK
                                                                 : NETHERNET_STATUS_CRYPTO_FAILURE;
}

/* Builds the DER encoding; mbedtls writes it at the end of the buffer, so it is moved to the front. */
static nethernet_status certificate_write(nethernet_certificate *certificate)
{
    uint8_t serial[CERTIFICATE_SERIAL_SIZE];
    nethernet_status status = nethernet_random_fill(serial, sizeof(serial));

    if (status != NETHERNET_STATUS_OK) {
        return status;
    }

    /* A positive serial number: the first bit of the DER integer must be clear. */
    serial[0] &= 0x7fu;
    serial[0] |= 0x01u;

    mbedtls_pk_context key;
    mbedtls_x509write_cert writer;
    mbedtls_pk_init(&key);
    mbedtls_x509write_crt_init(&writer);
    status = NETHERNET_STATUS_CRYPTO_FAILURE;

    if (mbedtls_pk_wrap_psa(&key, certificate->key) == 0) {
        mbedtls_x509write_crt_set_version(&writer, MBEDTLS_X509_CRT_VERSION_3);
        mbedtls_x509write_crt_set_md_alg(&writer, MBEDTLS_MD_SHA256);
        mbedtls_x509write_crt_set_subject_key(&writer, &key);
        mbedtls_x509write_crt_set_issuer_key(&writer, &key);

        const bool fields_set =
            mbedtls_x509write_crt_set_subject_name(&writer, CERTIFICATE_VALUE_CN_NETHERNET) == 0 &&
            mbedtls_x509write_crt_set_issuer_name(&writer, CERTIFICATE_VALUE_CN_NETHERNET) == 0 &&
            mbedtls_x509write_crt_set_serial_raw(&writer, serial, sizeof(serial)) == 0 &&
            mbedtls_x509write_crt_set_validity(&writer, CERTIFICATE_VALUE_NOT_BEFORE, CERTIFICATE_VALUE_NOT_AFTER) == 0;
        const int written =
            fields_set ? mbedtls_x509write_crt_der(&writer, certificate->der, sizeof(certificate->der)) : -1;

        if (written > 0) {
            certificate->der_size = (size_t)written;
            memmove(certificate->der, certificate->der + sizeof(certificate->der) - certificate->der_size,
                    certificate->der_size);
            status = nethernet_digest_sha256(certificate->der, certificate->der_size, certificate->fingerprint);
        }
    }

    mbedtls_x509write_crt_free(&writer);
    mbedtls_pk_free(&key);

    return status;
}

nethernet_status nethernet_certificate_create_self_signed(const nethernet_allocator *allocator,
                                                          nethernet_certificate **out_certificate)
{
    *out_certificate = NULL;
    nethernet_certificate *certificate = nethernet_allocate_zeroed(allocator, sizeof(*certificate),
                                                                   alignof(nethernet_certificate));

    if (certificate == NULL) {
        return NETHERNET_STATUS_OUT_OF_MEMORY;
    }

    certificate->allocator = *allocator;
    nethernet_status status = certificate_generate_key(&certificate->key);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_release(allocator, certificate, sizeof(*certificate));

        return status;
    }

    status = certificate_write(certificate);

    if (status != NETHERNET_STATUS_OK) {
        nethernet_certificate_destroy(certificate);

        return status;
    }

    *out_certificate = certificate;

    return NETHERNET_STATUS_OK;
}

const uint8_t *nethernet_certificate_der(const nethernet_certificate *certificate, size_t *out_size)
{
    *out_size = certificate->der_size;

    return certificate->der;
}

const uint8_t *nethernet_certificate_fingerprint(const nethernet_certificate *certificate)
{
    return certificate->fingerprint;
}

mbedtls_svc_key_id_t nethernet_certificate_key(const nethernet_certificate *certificate)
{
    return certificate->key;
}

void nethernet_certificate_destroy(nethernet_certificate *certificate)
{
    if (certificate == NULL) {
        return;
    }

    psa_destroy_key(certificate->key);
    const nethernet_allocator allocator = certificate->allocator;
    nethernet_release(&allocator, certificate, sizeof(*certificate));
}
