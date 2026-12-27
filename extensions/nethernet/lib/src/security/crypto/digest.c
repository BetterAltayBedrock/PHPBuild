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
 * @file digest.c
 * @brief One-shot SHA-1 and SHA-256 digests.
 */

#include "security/crypto/digest.h"

#include <psa/crypto.h>

static nethernet_status digest_compute(const psa_algorithm_t algorithm, const void *data, const size_t size,
                                       uint8_t *out_digest, const size_t digest_size)
{
    if ((data == NULL && size != 0) || out_digest == NULL) {
        return NETHERNET_STATUS_INVALID_ARGUMENT;
    }

    size_t written = 0;
    const psa_status_t result = psa_hash_compute(algorithm, data, size, out_digest, digest_size, &written);

    return result == PSA_SUCCESS && written == digest_size ? NETHERNET_STATUS_OK : NETHERNET_STATUS_CRYPTO_FAILURE;
}

nethernet_status nethernet_digest_md5(const void *data, const size_t size, uint8_t out_digest[NETHERNET_MD5_SIZE])
{
    return digest_compute(PSA_ALG_MD5, data, size, out_digest, NETHERNET_MD5_SIZE);
}

nethernet_status nethernet_digest_sha1(const void *data, const size_t size, uint8_t out_digest[NETHERNET_SHA1_SIZE])
{
    return digest_compute(PSA_ALG_SHA_1, data, size, out_digest, NETHERNET_SHA1_SIZE);
}

nethernet_status nethernet_digest_sha256(const void *data, const size_t size, uint8_t out_digest[NETHERNET_SHA256_SIZE])
{
    return digest_compute(PSA_ALG_SHA_256, data, size, out_digest, NETHERNET_SHA256_SIZE);
}
