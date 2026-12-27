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
 * @file random.h
 * @brief Cryptographically secure random bytes.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_RANDOM_H
#define NETHERNET_SECURITY_CRYPTO_RANDOM_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"

/**
 * @brief Fills a buffer with random bytes.
 *
 * @param buffer Destination; may be null when @p size is zero.
 * @param size   Number of bytes.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 * @note Thread-safe. Requires nethernet_crypto_library_acquire().
 */
nethernet_status nethernet_random_fill(void *buffer, size_t size);

/**
 * @brief Draws a random 64-bit value.
 *
 * @param out_value Receives the value.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_random_u64(uint64_t *out_value);

#endif /* NETHERNET_SECURITY_CRYPTO_RANDOM_H */
