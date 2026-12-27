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
 * @file digest.h
 * @brief One-shot SHA-1 and SHA-256 digests.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef NETHERNET_SECURITY_CRYPTO_DIGEST_H
#define NETHERNET_SECURITY_CRYPTO_DIGEST_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

#define NETHERNET_MD5_SIZE    16u /**< Size of an MD5 digest. */
#define NETHERNET_SHA1_SIZE   20u /**< Size of a SHA-1 digest. */
#define NETHERNET_SHA256_SIZE 32u /**< Size of a SHA-256 digest. */

/**
 * @brief Computes the MD5 digest of a byte range, for protocols that still require it (TURN long-term
 * credentials); never for new security uses.
 *
 * @param data       Bytes; may be null when @p size is zero.
 * @param size       Number of bytes.
 * @param out_digest Receives NETHERNET_MD5_SIZE bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_digest_md5(const void *data, size_t size, uint8_t out_digest[NETHERNET_MD5_SIZE]);

/**
 * @brief Computes the SHA-1 digest of a byte range.
 *
 * @param data       Bytes; may be null when @p size is zero.
 * @param size       Number of bytes.
 * @param out_digest Receives NETHERNET_SHA1_SIZE bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_digest_sha1(const void *data, size_t size, uint8_t out_digest[NETHERNET_SHA1_SIZE]);

/**
 * @brief Computes the SHA-256 digest of a byte range.
 *
 * @param data       Bytes; may be null when @p size is zero.
 * @param size       Number of bytes.
 * @param out_digest Receives NETHERNET_SHA256_SIZE bytes.
 * @return NETHERNET_STATUS_OK, NETHERNET_STATUS_INVALID_ARGUMENT or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_digest_sha256(const void *data, size_t size, uint8_t out_digest[NETHERNET_SHA256_SIZE]);

#endif /* NETHERNET_SECURITY_CRYPTO_DIGEST_H */
