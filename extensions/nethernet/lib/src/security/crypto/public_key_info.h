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
 * @file public_key_info.h
 * @brief DER SubjectPublicKeyInfo of P-256 and P-384 keys, the form of the base64 "cpk" claim.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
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
