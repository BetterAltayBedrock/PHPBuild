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
 * @file ec_public_point.h
 * @brief Public point of a P-256 or P-384 key in affine coordinates.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_EC_PUBLIC_POINT_H
#define NETHERNET_SECURITY_CRYPTO_EC_PUBLIC_POINT_H

#include <stddef.h>
#include <stdint.h>

#include "security/crypto/verification_key.h"

#define NETHERNET_EC_P256_COORDINATE_SIZE 32u                               /**< Coordinate of a P-256 point. */
#define NETHERNET_EC_P384_COORDINATE_SIZE 48u                               /**< Coordinate of a P-384 point. */
#define NETHERNET_EC_COORDINATE_LIMIT     NETHERNET_EC_P384_COORDINATE_SIZE /**< Largest coordinate. */

/** @brief Affine point with the algorithm that fixes its curve. */
typedef struct nethernet_ec_public_point {
    nethernet_signature_algorithm algorithm;  /**< NETHERNET_SIGNATURE_ES256 (P-256) or NETHERNET_SIGNATURE_ES384
                                                   (P-384). */
    size_t size;                              /**< Size of each coordinate, by the curve. */
    uint8_t x[NETHERNET_EC_COORDINATE_LIMIT]; /**< Big-endian x coordinate. */
    uint8_t y[NETHERNET_EC_COORDINATE_LIMIT]; /**< Big-endian y coordinate. */
} nethernet_ec_public_point;

/**
 * @brief Imports a point as a verification key for its algorithm.
 *
 * @param point Point.
 * @param out   Key to fill.
 * @return The statuses of nethernet_verification_key_import_ec().
 */
static inline nethernet_status nethernet_ec_public_point_import(const nethernet_ec_public_point *point,
                                                                nethernet_verification_key *out)
{
    return nethernet_verification_key_import_ec(out, point->algorithm, point->x, point->y, point->size);
}

#endif /* NETHERNET_SECURITY_CRYPTO_EC_PUBLIC_POINT_H */
