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
 * @file public_key_info.h
 * @brief DER SubjectPublicKeyInfo of P-256 and P-384 keys, the form of the base64 "cpk" claim.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_PUBLIC_KEY_INFO_H
#define NETHERNET_SECURITY_CRYPTO_PUBLIC_KEY_INFO_H

#include <stddef.h>
#include <stdint.h>

#include "nethernet/status.h"
#include "security/crypto/ec_public_point.h"

#define NETHERNET_PUBLIC_KEY_INFO_LIMIT 120u /**< Size of a P-384 structure, the largest written or read. */

/**
 * @brief Reads an uncompressed P-256 or P-384 key in DER SubjectPublicKeyInfo form.
 *
 * @param der  Encoded structure.
 * @param size Its size.
 * @param out  Receives the point.
 * @return NETHERNET_STATUS_OK, or NETHERNET_STATUS_MALFORMED for any other structure or curve.
 */
nethernet_status nethernet_public_key_info_read(const uint8_t *der, size_t size, nethernet_ec_public_point *out);

/**
 * @brief Writes a point in DER SubjectPublicKeyInfo form.
 *
 * @param point    Point.
 * @param out      Destination.
 * @param capacity Destination size; NETHERNET_PUBLIC_KEY_INFO_LIMIT always fits.
 * @return Bytes written, or 0 when @p capacity is too small.
 */
size_t nethernet_public_key_info_write(const nethernet_ec_public_point *point, uint8_t *out, size_t capacity);

#endif /* NETHERNET_SECURITY_CRYPTO_PUBLIC_KEY_INFO_H */
