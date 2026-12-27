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
 * @file compiler_attributes.h
 * @brief Compiler attributes used inside the library, mapped to each supported compiler.
 */

#ifndef NETHERNET_CORE_BASE_COMPILER_ATTRIBUTES_H
#define NETHERNET_CORE_BASE_COMPILER_ATTRIBUTES_H

/** @brief Number of elements of an array whose size is known at compile time. */
#define NETHERNET_ARRAY_LENGTH(array) (sizeof(array) / sizeof((array)[0]))

#endif /* NETHERNET_CORE_BASE_COMPILER_ATTRIBUTES_H */
