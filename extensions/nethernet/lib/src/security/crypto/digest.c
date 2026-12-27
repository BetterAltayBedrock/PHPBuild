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
 * @file digest.c
 * @brief One-shot SHA-1 and SHA-256 digests.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
