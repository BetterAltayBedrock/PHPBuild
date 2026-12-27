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
 * @file random_uuid.h
 * @brief Random version 4 UUIDs in text form.
 */

#ifndef NETHERNET_SECURITY_CRYPTO_RANDOM_UUID_H
#define NETHERNET_SECURITY_CRYPTO_RANDOM_UUID_H

#include <stdbool.h>

#include "nethernet/status.h"

#define NETHERNET_UUID_TEXT_SIZE 37u /**< 36 characters and a terminator. */

/**
 * @brief Generates a random UUID such as "1b4e28ba-2fa1-41d2-883f-0016d3cca427".
 *
 * @param out       Receives the terminated text.
 * @param uppercase Use uppercase hexadecimal digits.
 * @return NETHERNET_STATUS_OK or NETHERNET_STATUS_CRYPTO_FAILURE.
 */
nethernet_status nethernet_random_uuid(char out[NETHERNET_UUID_TEXT_SIZE], bool uppercase);

#endif /* NETHERNET_SECURITY_CRYPTO_RANDOM_UUID_H */
