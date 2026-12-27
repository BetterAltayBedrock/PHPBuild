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
 * @file version.h
 * @brief Library version, at compile time and at run time.
 */

#ifndef NETHERNET_VERSION_H
#define NETHERNET_VERSION_H

#include <stdint.h>

#include "nethernet/linkage.h"

NETHERNET_EXTERN_C_BEGIN

#define NETHERNET_VERSION_MAJOR 0 /**< Incompatible API changes. */
#define NETHERNET_VERSION_MINOR 1 /**< Compatible additions. */
#define NETHERNET_VERSION_PATCH 0 /**< Compatible fixes. */

/** @brief Version encoded as 0xMMmmpp00, comparable with relational operators. */
#define NETHERNET_VERSION_NUMBER                                                                                       \
    ((uint32_t)(((uint32_t)NETHERNET_VERSION_MAJOR << 24) | ((uint32_t)NETHERNET_VERSION_MINOR << 16) |                \
                ((uint32_t)NETHERNET_VERSION_PATCH << 8)))

/**
 * @brief Returns the version of the linked library.
 *
 * @return Version encoded like NETHERNET_VERSION_NUMBER.
 */
NETHERNET_API uint32_t nethernet_version_number(void);

/**
 * @brief Returns the version of the linked library as "major.minor.patch".
 *
 * @return Static string. Never null.
 */
NETHERNET_API const char *nethernet_version_text(void);

NETHERNET_EXTERN_C_END

#endif /* NETHERNET_VERSION_H */
